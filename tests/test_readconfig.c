/*
**++
**  FACILITY:  utility_routines - regression tests
**
**  ABSTRACT:	__util$readconfig() and the way it reads the lines of the file.
**	Pinned: a read error of the file is not its end - it is logged with errno and the status
**	is STS$K_ERROR, a line cut by the error is not taken (an I/O fault after N octets of the
**	file, every N); a directory opened as the file is a read error too; a last line without
**	a line feed is a line; a line of 254 octets is read, a longer one is refused unless the
**	rest of it is a comment, and its rest is never a line of its own; a NUL octet before the
**	comment refuses the line, a NUL in the comment does not matter.
**
**	The I/O fault: built with __TEST_FOPEN_WRAP__ and linked with -Wl,--wrap=fopen, the
**	fopen() of the library comes here (__wrap_fopen) and, while armed for that path, returns
**	a stream (fopencookie) over the real one which gives N octets and then fails with EIO.
**	A shim of read() would not do: the stdio of glibc reads through its internal __read(),
**	which neither LD_PRELOAD nor the image can stand in front of.
**
**  AUTHOR:  StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)
**
**  CREATION DATE:  29-NOV-2026
**
**  MODIFICATION HISTORY:
**
**	29-NOV-2026	RRL	Initial version (TheWorks todo of 29-NOV-2026: __util$readconfig() took a read
**				error for the end of the file).
**
**	03-DEC-2026	RRL	1.9.7 : fopen64() wrapped too: on a 32-bit target with _FILE_OFFSET_BITS=64 (the armhf, mips and mipsel
**				jobs of the CI, Ubuntu 24.04 compilers) the library calls it, and the I/O fault cases failed there (TheWorks 49-69).
**
**	03-DEC-2026	RRL	1.9.8 : the OPTS table gets its addresses at run time - its entries are packed, and the Darwin arm64
**				linker refused the static pointers that were not 8-aligned (macOS CI).
**
**  MODULE:  test_readconfig.c
**--
*/
#define _GNU_SOURCE
#define __MODULE__ "RDCF$"

#ifdef	_WIN32
#include <stdio.h>

int main (void)
{
	printf("== readconfig regression: skipped, it needs POSIX (mkstemp, pread) ==\n");
	return	0;
}
#else
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include "test_harness.h"
#include "utility_routines.h"

/* One OPTS entry, the name ASC braced - $ASCINI() leans on brace elision, which -Wmissing-braces dislikes */
#define	OPT_END	{ {0, {0}}, NULL, 0, 0 }
#define	OPT(n, p, sz, ty)	{ {(unsigned char) (sizeof(n) - 1), {n}}, (p), (sz), (ty) }

static int	s_logfd = -1;
static char	s_logname [] = "/tmp/test_readconfig_XXXXXX";
static char	s_path [64];

static int	s_ns, s_trace;
static unsigned short	s_port;
static ASC	s_logf;
/* The addresses go in at run time (s_tblinit()): up to 1.10.x OPTS was packed (pack 1: alignment 1, 276 octets an entry),
** .ptr of a static table could be anywhere, and the linker of Darwin arm64 refused a static pointer that is not 8-aligned
** ("pointer not aligned in '__MergedGlobals'").  Since 1.11.0 OPTS is naturally aligned (tests/test_layout.c checks it).
*/
static OPTS	s_tbl [] = {
		OPT("nserver", NULL,	0, OPTS$K_INT),
		OPT("trace", NULL,	0, OPTS$K_OPT),
		OPT("port", NULL,	0, OPTS$K_PORT),
		OPT("logfile", NULL,	ASC$K_SZ, OPTS$K_STR),
		OPT_END
	};

static void s_tblinit (void)
{
	s_tbl[0].ptr = &s_ns;
	s_tbl[1].ptr = &s_trace;
	s_tbl[2].ptr = &s_port;
	s_tbl[3].ptr = &s_logf;
}

static void s_logreset (void)
{
	if ( ftruncate(s_logfd, 0) || (0 > lseek(s_logfd, 0, SEEK_SET)) )
		printf("  (log file reset failed)\n");
}

static const char *s_logtext (void)
{
static char	l_buf [8192];
ssize_t	l_n = pread(s_logfd, l_buf, sizeof(l_buf) - 1, 0);

	l_buf[(l_n > 0) ? l_n : 0] = '\0';
	return	l_buf;
}

/* The file is written as given, <a_len> octets: NUL octets and a missing last LF included */
static void s_writefile (const void *a_text, size_t a_len)
{
int	l_fd = open(s_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);

	if ( (0 > l_fd) || ((ssize_t) a_len != write(l_fd, a_text, a_len)) )
		printf("  (writing %s failed, errno %d)\n", s_path, errno);
	if ( 0 <= l_fd )
		close(l_fd);
}

static int s_read (void)
{
	s_ns = s_trace = 0;
	s_port = 0;
	memset(&s_logf, 0, sizeof(s_logf));
	s_logreset();

	return	__util$readconfig(s_path, s_tbl);
}

#ifdef	__TEST_FOPEN_WRAP__
/* The I/O fault: <s_budget> octets of the armed path are given, then every read fails with EIO */
FILE	*__real_fopen (const char *, const char *);

static const char	*s_armpath;
static size_t	s_budget;
static int	s_wrapped;

static ssize_t s_ckread (void *a_ck, char *a_buf, size_t a_n)
{
size_t	l_n;

	if ( !s_budget )
		{
		errno = EIO;
		return	-1;
		}

	l_n = fread(a_buf, 1, (a_n < s_budget) ? a_n : s_budget, (FILE *) a_ck);
	s_budget -= l_n;

	return	(ssize_t) l_n;
}

static int s_ckclose (void *a_ck)
{
	return	fclose((FILE *) a_ck);
}

FILE	*__wrap_fopen (const char *a_path, const char *a_mode)
{
FILE	*l_real = __real_fopen(a_path, a_mode);
cookie_io_functions_t	l_io = { s_ckread, NULL, NULL, s_ckclose };
FILE	*l_f;

	if ( !l_real || !s_armpath || strcmp(a_path, s_armpath) )
		return	l_real;

	s_wrapped++;

	if ( !(l_f = fopencookie(l_real, a_mode, l_io)) )
		fclose(l_real);

	return	l_f;
}

/* A 32-bit target with a 64-bit off_t (_FILE_OFFSET_BITS=64: the default of Ubuntu 24.04's armhf and MIPS compilers, the
** 64-bit time_t transition) has fopen() renamed to fopen64() by <stdio.h>: the library calls that one, and it is wrapped too
** (-Wl,--wrap=fopen64).  The real open is the same __real_fopen(): the test's files are small.
*/
FILE	*__wrap_fopen64 (const char *a_path, const char *a_mode);
FILE	*__wrap_fopen64 (const char *a_path, const char *a_mode)
{
	return	__wrap_fopen(a_path, a_mode);
}

static void s_eio (void)
{
static const char	l_text [] = "-nserver=11\n-trace\n-port=4021\n-logfile=abc";
size_t	l_n, l_len = sizeof(l_text) - 1, l_bad = 0;
int	l_sts;

	s_writefile(l_text, l_len);

	/* The whole file: all the lines are taken */
	s_armpath = s_path;
	s_wrapped = 0;
	s_budget = SIZE_MAX;
	l_sts = s_read();

	if ( !s_wrapped )
		{
		CHECK( 0, "the fopen() of the library did not come to the wrapper (-Wl,--wrap=fopen,--wrap=fopen64): the I/O fault cases can not run");
		s_armpath = NULL;
		return;
		}

	CHECK( (STS$K_SUCCESS == l_sts) && (11 == s_ns) && s_trace && (4021 == s_port) && !strcmp(s_logf.sts, "abc"),
		"EIO: with no fault the %zu octets of the file are read whole (status %d, log '%s')", l_len, l_sts, s_logtext());

	/* An I/O fault after every N octets: an error, logged, and no line cut by it is taken */
	for ( l_n = 0; l_n < l_len; l_n++ )
		{
		s_budget = l_n;
		l_sts = s_read();

		if ( (1 & l_sts) || !strstr(s_logtext(), "Error reading the file") || !strstr(s_logtext(), "errno = 5") )
			{
			l_bad++;
			printf("  EIO after %zu octets: status %d, log '%s'\n", l_n, l_sts, s_logtext());
			}

		/* What a whole line gives - or nothing: never a value cut short */
		if ( (s_ns && (11 != s_ns)) || (s_port && (4021 != s_port)) || (s_logf.len && strcmp(s_logf.sts, "abc")) )
			{
			l_bad++;
			printf("  EIO after %zu octets: a cut line was taken: nserver %d, port %u, logfile '%s'\n", l_n, s_ns, s_port, s_logf.sts);
			}

		/* A line counts only when its LF has been read (or, the last one, the end of the file) */
		if ( (l_n >= 12) != (11 == s_ns) || (l_n >= 19) != (0 != s_trace) || (l_n >= 30) != (4021 == s_port) || s_logf.len )
			{
			l_bad++;
			printf("  EIO after %zu octets: lines taken: nserver %d, trace %d, port %u, logfile '%s'\n", l_n, s_ns, s_trace, s_port, s_logf.sts);
			}
		}

	CHECK( !l_bad, "EIO after each of 0..%zu octets: STS$K_ERROR, 'Error reading the file ... errno = 5' logged, only the whole lines before it taken", l_len - 1);

	s_armpath = NULL;
}
#endif	/* __TEST_FOPEN_WRAP__ */

int main (void)
{
char	l_buf [1024];
size_t	l_k;
int	l_sts;

	printf("== readconfig regression ==\n");
	s_tblinit();

	if ( 0 > (s_logfd = mkstemp(s_logname)) )
		{
		printf("  FAIL: no temporary file\n");
		return	1;
		}
	__util$setlogfd(s_logfd);
	snprintf(s_path, sizeof(s_path), "%s.cfg", s_logname);

	/* A last line without a line feed is a line */
	s_writefile("-nserver=5\n-port=4022", 21);
	l_sts = s_read();
	CHECK( (STS$K_SUCCESS == l_sts) && (5 == s_ns) && (4022 == s_port) && !*s_logtext(), "a last line without LF is read (status %d, port %u, log '%s')", l_sts, s_port, s_logtext());

	s_writefile("-trace", 6);
	l_sts = s_read();
	CHECK( (STS$K_SUCCESS == l_sts) && s_trace, "a file of one line without LF is read (status %d)", l_sts);

	s_writefile("", 0);
	l_sts = s_read();
	CHECK( (STS$K_SUCCESS == l_sts) && !*s_logtext(), "an empty file: STS$K_SUCCESS, nothing logged (status %d)", l_sts);

	/* 254 octets in the line: read; 255: refused, with or without the LF, and the next line read */
	for ( int l_last = 0; l_last < 2; l_last++ )
		{
		memcpy(l_buf, "-logfile=", 9);
		memset(l_buf + 9, 'v', 254 - 9);
		l_k = 254;
		if ( !l_last )
			l_buf[l_k++] = '\n';
		s_writefile(l_buf, l_k);
		l_sts = s_read();
		CHECK( (STS$K_SUCCESS == l_sts) && (254 - 9 == s_logf.len), "a line of 254 octets%s is read (status %d, %u octets of value)", l_last ? " without LF" : "", l_sts, s_logf.len);

		memcpy(l_buf, "-logfile=", 9);
		memset(l_buf + 9, 'v', 255 - 9);
		l_k = 255;
		if ( !l_last )
			{
			memcpy(l_buf + l_k, "\n-nserver=9\n", 12);
			l_k += 12;
			}
		s_writefile(l_buf, l_k);
		l_sts = s_read();
		CHECK( !(1 & l_sts) && !s_logf.len && strstr(s_logtext(), "longer than 254") && (l_last || (9 == s_ns)),
			"a line of 255 octets%s is refused, logged%s (status %d, log '%.80s')", l_last ? " without LF" : "", l_last ? "" : ", the next line read", l_sts, s_logtext());
		}

	/* A long line whose comment marker is its 255th octet: the rest is a comment, the line is taken (as with fgets()) */
	memcpy(l_buf, "-logfile=", 9);
	memset(l_buf + 9, 'v', 245);
	memcpy(l_buf + 254, "!c\n-nserver=1\n", 14);
	s_writefile(l_buf, 268);
	l_sts = s_read();
	CHECK( (STS$K_SUCCESS == l_sts) && (245 == s_logf.len) && (1 == s_ns), "a long line with '!' as its 255th octet is taken (status %d, %u octets of value, log '%.80s')", l_sts, s_logf.len, s_logtext());

	/* A long line is never split: what is past the buffer is not a line of its own, even if it looks like one */
	memcpy(l_buf, "-logfile=", 9);
	memset(l_buf + 9, 'v', 300);
	memcpy(l_buf + 309, "-nserver=3\n-trace\n", 18);
	s_writefile(l_buf, 327);
	l_sts = s_read();
	CHECK( !(1 & l_sts) && !s_ns && s_trace && !s_logf.len, "the rest of a long line is dropped, not read as a line (nserver %d, trace %d)", s_ns, s_trace);

	/* A NUL octet: before the comment it refuses the line, loud; inside the comment it does not matter */
	s_writefile("-logfile=ab\0cd\n-nserver=6\n", 26);
	l_sts = s_read();
	CHECK( !(1 & l_sts) && !s_logf.len && (6 == s_ns) && strstr(s_logtext(), "NUL"), "a NUL in the value refuses the line, logged, the next line read (status %d, log '%s')", l_sts, s_logtext());

	s_writefile("-nserver=7\0junk\n", 16);
	l_sts = s_read();
	CHECK( !(1 & l_sts) && !s_ns, "'-nserver=7<NUL>junk' is refused, not taken as 7 (status %d, nserver %d)", l_sts, s_ns);

	/* The NUL early in a line longer than the buffer: it was cut there and its rest read as further lines */
	memcpy(l_buf, "-nserver=8", 10);
	l_buf[10] = '\0';
	memset(l_buf + 11, 'x', 244);
	memcpy(l_buf + 255, "-trace\n", 7);
	s_writefile(l_buf, 262);
	l_sts = s_read();
	CHECK( !(1 & l_sts) && !s_ns && !s_trace, "a long line with an early NUL: refused whole, nothing taken (status %d, nserver %d, trace %d)", l_sts, s_ns, s_trace);

	s_writefile("-nserver=8 ! a\0b\n-trace\n", 24);
	l_sts = s_read();
	CHECK( (STS$K_SUCCESS == l_sts) && (8 == s_ns) && s_trace && !*s_logtext(), "a NUL inside the comment does not matter (status %d, log '%s')", l_sts, s_logtext());

	/* A directory opens for reading on Linux and fails at the first read (EISDIR): an error, not an empty file */
#ifdef	__linux__
	{
	FILE	*l_f = fopen("/", "r");

	if ( l_f )
		{
		fclose(l_f);
		s_logreset();
		l_sts = __util$readconfig("/", s_tbl);
		CHECK( !(1 & l_sts) && strstr(s_logtext(), "Error reading the file"), "a directory as the file: a read error, logged (status %d, log '%s')", l_sts, s_logtext());
		}
	else	printf("  (a directory does not open for reading here: the EISDIR case is skipped)\n");
	}
#endif

#ifdef	__TEST_FOPEN_WRAP__
	s_eio();
#else
	printf("  (built without the fopen() wrapper: the I/O fault cases are skipped)\n");
#endif

	unlink(s_path);
	close(s_logfd);
	unlink(s_logname);

	TEST_DONE();
}

#endif	/* _WIN32 */

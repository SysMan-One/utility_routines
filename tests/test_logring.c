/*
**++
**  FACILITY:  utility_routines - regression tests
**
**  ABSTRACT:  The log ring (TheWorks 50-3, StarLet 1.10.0) and the counting of failed log writes:
**	- the ring on and off give the same records (but the time);
**	- the order and the sequence numbers have no gaps, one thread and several;
**	- a full ring with a consumer which does not read: an exact loss record (count, seq range, codes),
**	  the sums match; ERROR waits, the wait has a limit, a timed-out wait is not repeated;
**	- a partial write is resumed; pipe, socketpair, file, /dev/null;
**	- a slow consumer does not hold the caller;
**	- fork(): the child does not write the parent's records;
**	- the exit flush is bounded with a hung consumer and complete with a live one;
**	- a record cut at 2047 octets is marked;
**	- a failed write is counted and summarised (LOGWRERR), the ring off and on.
**	POSIX only.  STARLET_LOGRING_QUICK=1 - fewer records (the ThreadSanitizer build).
**
**  MODULE:  test_logring.c
**
**  AUTHOR:  StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)
**
**  CREATION DATE:  7-DEC-2026
**--
*/
#ifndef	_GNU_SOURCE
#define	_GNU_SOURCE	1			/* posix_openpt() and the rest in the C11 mode of glibc	*/
#endif
#define	__MODULE__	"LRT$"
#define	__FAC__		"LRT"

#include	<stdio.h>
#include	<stdlib.h>
#include	<string.h>
#include	<unistd.h>
#include	<fcntl.h>
#include	<errno.h>
#include	<signal.h>
#include	<time.h>
#include	<poll.h>
#include	<pthread.h>
#include	<sys/types.h>
#include	<sys/socket.h>
#include	<sys/wait.h>
#include	<sys/stat.h>
#include	<sys/resource.h>
#include	<sys/time.h>
#include	<setjmp.h>

#include	"utility_routines.h"
#include	"starlet.h"
#include	"test_harness.h"

#define	LRT$K_FACNO	0x07F1				/* TFAC, the facility of the StarLet tests (doc/FACILITIES.txt)	*/
#define	LRT$_BAD	($DEFFAC(LRT$K_FACNO) | $DEFMSG(11) | $DEFSEV(STS$K_INFO))
#define	LRT$_NEW	($DEFFAC(LRT$K_FACNO) | $DEFMSG(12) | $DEFSEV(STS$K_INFO))
#define	LRT$_ERR	($DEFFAC(LRT$K_FACNO) | $DEFMSG(13) | $DEFSEV(STS$K_ERROR))
#define	LRT$_LONG	($DEFFAC(LRT$K_FACNO) | $DEFMSG(14) | $DEFSEV(STS$K_INFO))

static	EMSG_RECORD		s_msgs [4 + 10];
static	EMSG_RECORD_DESC	s_dsc;
static	int			s_quick;

static	void	s_setmsg (EMSG_RECORD *a_rec, int a_sts, const char *a_mnem, const char *a_fao)
{
size_t	l_len = strlen(a_fao);

	a_rec->sts = a_sts;
	a_rec->textl = (unsigned char) l_len;
	memcpy(a_rec->text, a_fao, l_len + 1);
	a_rec->mnemonic = a_mnem;
}

static	int64_t	s_nowms (void)
{
struct timespec l_ts;

	clock_gettime(CLOCK_MONOTONIC, &l_ts);
	return	(int64_t) l_ts.tv_sec * 1000 + l_ts.tv_nsec / 1000000;
}

static	int64_t	s_nowus (void)
{
struct timespec l_ts;

	clock_gettime(CLOCK_MONOTONIC, &l_ts);
	return	(int64_t) l_ts.tv_sec * 1000000 + l_ts.tv_nsec / 1000;
}

static	volatile int * volatile	s_badp = (volatile int *) 8;	/* A fault, through a pointer the compiler does not follow	*/

/* The sanitizers: gcc tells them by __SANITIZE_ADDRESS__/__SANITIZE_THREAD__, clang by __has_feature() */
#if	defined(__SANITIZE_THREAD__)
#define	LRT$K_TSAN	1
#elif	defined(__has_feature)
#if	__has_feature(thread_sanitizer)
#define	LRT$K_TSAN	1
#endif
#endif
#ifndef	LRT$K_TSAN
#define	LRT$K_TSAN	0
#endif

#if	defined(__SANITIZE_ADDRESS__)
#define	LRT$K_ASAN	1
#elif	defined(__has_feature)
#if	__has_feature(address_sanitizer)
#define	LRT$K_ASAN	1
#endif
#endif
#ifndef	LRT$K_ASAN
#define	LRT$K_ASAN	0
#endif

#define	LRT$K_SANITIZED	(LRT$K_ASAN || LRT$K_TSAN)		/* The fault cases are the sanitizer's own then	*/

/* An integer division by zero traps only on x86 (aarch64 gives 0); __builtin_trap() is SIGILL on x86 and on 32-bit ARM (udf),
** SIGTRAP elsewhere (aarch64 brk, mips teq, ppc tw, riscv ebreak) */
#if	defined(__x86_64__) || defined(__i386__)
#define	LRT$K_X86	1
#else
#define	LRT$K_X86	0
#endif

#if	LRT$K_X86 || defined(__arm__)
#define	LRT$K_TRAPSIG	SIGILL
#else
#define	LRT$K_TRAPSIG	SIGTRAP
#endif

#ifdef	__APPLE__
#define	LRT$K_THROVF	SIGBUS		/* macOS: the guard page of a thread's stack gives SIGBUS	*/
#else
#define	LRT$K_THROVF	SIGSEGV
#endif

/* The child died of <a_sig> (the fault tests which a sanitizer would take run only in builds without one) */
static	int	s_diedof (int a_st, int a_sig)
{
	return	WIFSIGNALED(a_st) && (WTERMSIG(a_st) == a_sig);
}

/* ---------------------------------------------------------------- a growing buffer and a reader thread */

typedef struct {
	char	*p;
	size_t	len, cap;
} BUF;

static	void	s_bufadd (BUF *a_b, const char *a_p, size_t a_n)
{
	if ( a_b->len + a_n + 1 > a_b->cap )
		{
		a_b->cap = (a_b->len + a_n + 1) * 2;
		a_b->p = realloc(a_b->p, a_b->cap);
		}
	memcpy(a_b->p + a_b->len, a_p, a_n);
	a_b->len += a_n;
	a_b->p[a_b->len] = '\0';
}

typedef struct {
	int		fd;
	volatile int	go;			/* 0 - do not read yet, 1 - read		*/
	volatile int	stop;			/* 1 - read what is there and end		*/
	unsigned	rate;			/* octets per second, 0 - as fast as it comes	*/
	BUF		b;
	pthread_t	th;
} READER;

static	void *	s_reader (void *a_arg)
{
READER	*l_r = a_arg;
char	l_buf [8192];
ssize_t	l_n;
struct pollfd l_pfd;
unsigned l_rate;

	for ( ;; )
		{
		if ( !__atomic_load_n(&l_r->go, __ATOMIC_ACQUIRE) )
			{
			if ( __atomic_load_n(&l_r->stop, __ATOMIC_ACQUIRE) )
				break;
			usleep(1000);
			continue;
			}

		l_pfd.fd = l_r->fd;
		l_pfd.events = POLLIN;
		if ( 0 >= poll(&l_pfd, 1, 20) )
			{
			if ( __atomic_load_n(&l_r->stop, __ATOMIC_ACQUIRE) )
				break;
			continue;
			}

		l_rate = __atomic_load_n(&l_r->rate, __ATOMIC_RELAXED);
		l_n = read(l_r->fd, l_buf, l_rate ? $MIN((size_t) l_rate / 100, sizeof(l_buf)) : sizeof(l_buf));
		if ( l_n <= 0 )
			break;

		s_bufadd(&l_r->b, l_buf, (size_t) l_n);

		if ( l_rate )
			usleep(10000);
		}

	return	NULL;
}

static	void	s_rdstart (READER *a_r, int a_fd, int a_go, unsigned a_rate)
{
	memset(a_r, 0, sizeof(*a_r));
	a_r->fd = a_fd;
	a_r->go = a_go;
	a_r->rate = a_rate;
	pthread_create(&a_r->th, NULL, s_reader, a_r);
}

static	void	s_rdstop (READER *a_r)
{
	__atomic_store_n(&a_r->go, 1, __ATOMIC_RELEASE);
	__atomic_store_n(&a_r->stop, 1, __ATOMIC_RELEASE);
	pthread_join(a_r->th, NULL);
}

/* ---------------------------------------------------------------- parsing the records */

/* The sequence number of a record "DD-MM-YYYY HH:MM:SS.fff <tid> #<seq> ...", -1 - none */
static	long long	s_seqof (const char *a_line)
{
const char *l_p = strstr(a_line, " #");

	if ( !l_p || (l_p - a_line > 48) )
		return	-1;
	return	strtoll(l_p + 2, NULL, 10);
}

/* The number of lines holding <a_what> */
static	unsigned	s_count (const char *a_text, const char *a_what)
{
unsigned	l_n = 0;
const char	*l_p = a_text;

	while ( l_p && (l_p = strstr(l_p, a_what)) )
		{
		l_n++;
		l_p += strlen(a_what);
		}
	return	l_n;
}

/* Read a whole file */
static	void	s_readfile (const char *a_path, BUF *a_b)
{
char	l_buf [8192];
ssize_t	l_n;
int	l_fd = open(a_path, O_RDONLY);

	memset(a_b, 0, sizeof(*a_b));
	s_bufadd(a_b, "", 0);
	if ( l_fd < 0 )
		return;
	while ( 0 < (l_n = read(l_fd, l_buf, sizeof(l_buf))) )
		s_bufadd(a_b, l_buf, (size_t) l_n);
	close(l_fd);
}

static	int	s_tmpfile (char *a_path)
{
	strcpy(a_path, TEST$TMP "logring_XXXXXX");
	return	mkstemp(a_path);
}

/* ---------------------------------------------------------------- 1. on and off: the same records */

static	void	s_records (void)
{
static const char l_data [40] = "0123456789abcdefghijklmnopqrstuvwxyzABCD";

	$LOG(STS$K_INFO, "printf record %d of '%s'", 1, "one");
	$LOG_FAO(STS$K_WARN, "FAO record !UL of '!AZ'", 2, "two");
	$PUTMSG_FAO(LRT$_BAD, 3, "three");
	$PUTMSG_FAO(LRT$_NEW, 4);
	__util$log_fao("XYZ", STS$K_ERROR, "a release record !UL", 1, 5);
	__util$putmsg_fao(LRT$_NEW, 1, (fao_prm_t) 6);
	__util$out("a raw line %d", 7);
	$DUMPHEX(l_data, sizeof(l_data));
	$LOG_FAO(STS$K_INFO | STS$M_SYSLOG, "with SYSLOG !UL", 8);
}

/* The record without its time, "DD-MM-YYYY HH:MM:SS.mmm " - 24 octets - of a line which has one */
static	void	s_strip (BUF *a_in, BUF *a_out)
{
char	*l_p = a_in->p, *l_e;

	memset(a_out, 0, sizeof(*a_out));
	s_bufadd(a_out, "", 0);
	while ( l_p && *l_p )
		{
		l_e = strchr(l_p, '\n');
		l_e = l_e ? l_e + 1 : l_p + strlen(l_p);
		if ( (l_e - l_p > 24) && (l_p[2] == '-') && (l_p[5] == '-') && (l_p[19] == '.') )
			s_bufadd(a_out, l_p + 24, (size_t) (l_e - l_p - 24));
		else	s_bufadd(a_out, l_p, (size_t) (l_e - l_p));
		l_p = l_e;
		}
}

static	void	s_onoff (void)
{
char	l_p1 [64], l_p2 [64];
int	l_f1 = s_tmpfile(l_p1), l_f2 = s_tmpfile(l_p2);
BUF	l_b1, l_b2, l_s1, l_s2;

	printf("-- ring off and on: the same records\n");

	__util$setlogfd(l_f1);
	s_records();

	CHECK( 1 & __util$logring_init(0, 0, 0, 0), "logring_init(defaults)");
	CHECK( UTIL$_LOGACTIVE == __util$logring_init(0, 0, 0, 0), "a second logring_init() -> LOGACTIVE");
	__util$setlogfd(l_f2);
	s_records();
	CHECK( 1 & __util$logflush(1000), "flush to a file");
	CHECK( 1 & __util$logring_end(0), "logring_end()");
	__util$setlogfd(STDOUT_FILENO);

	s_readfile(l_p1, &l_b1);
	s_readfile(l_p2, &l_b2);
	s_strip(&l_b1, &l_s1);
	s_strip(&l_b2, &l_s2);

	CHECK( l_b1.len > 200 && s_count(l_b1.p, "\n") == s_count(l_b2.p, "\n"), "the same number of lines (%u, %u)",
		s_count(l_b1.p, "\n"), s_count(l_b2.p, "\n"));
	CHECK( !strcmp(l_s1.p, l_s2.p), "the same records but the time:\n--- off:\n%s--- on:\n%s", l_s1.p, l_s2.p);
	CHECK( strstr(l_s2.p, "%TFAC-I-BAD, bad frame 3 three") != NULL, "a $PUTMSG_FAO record through the ring");

	close(l_f1); close(l_f2); unlink(l_p1); unlink(l_p2);
	free(l_b1.p); free(l_b2.p); free(l_s1.p); free(l_s2.p);
}

/* ---------------------------------------------------------------- 2. order and sequence */

/* Lines of <a_b> with a sequence number: consecutive from <a_first>, no gaps; returns how many */
static	long long	s_seqcheck (BUF *a_b, long long a_first, int *a_ok)
{
char	*l_p = a_b->p, *l_e;
long long l_exp = a_first, l_s, l_n = 0;

	*a_ok = 1;
	while ( l_p && *l_p )
		{
		l_e = strchr(l_p, '\n');
		if ( l_e )
			*l_e = '\0';
		if ( 0 <= (l_s = s_seqof(l_p)) )
			{
			const char *l_ll = strstr(l_p, "%UTILS-W-LOGLOST, ");

			/* A loss record: its range is the gap, it has the number after it */
			if ( l_ll && (l_ll = strstr(l_ll, " seq ")) )
				{
				long long l_a = strtoll(l_ll + 5, NULL, 10), l_z = strtoll(strstr(l_ll, "..") + 2, NULL, 10);

				if ( l_n && (l_a != l_exp) && *a_ok )
					{
					printf("  the loss record starts at %lld where %lld expected\n", l_a, l_exp);
					*a_ok = 0;
					}
				l_exp = l_z + 1;
				}

			if ( (a_first == -1) && !l_n )
				l_exp = l_s;			/* Any start: the numbers are per process	*/
			if ( (l_s != l_exp) && *a_ok )
				{
				printf("  seq %lld where %lld expected: '%.80s'\n", l_s, l_exp, l_p);
				*a_ok = 0;
				}
			l_exp = l_s + 1;
			l_n++;
			}
		if ( l_e )
			*l_e = '\n';
		l_p = l_e ? l_e + 1 : NULL;
		}

	return	l_n;
}

#define	LRT$K_THREADS	4

static	volatile int	s_thgo, s_thdone;

static	void *	s_thlog (void *a_arg)
{
long	l_i, l_id = (long) a_arg, l_n = s_quick ? 2000 : 20000;

	while ( !__atomic_load_n(&s_thgo, __ATOMIC_ACQUIRE) )
		;
	for ( l_i = 0; l_i < l_n; l_i++ )
		$LOG_FAO(STS$K_INFO, "thread !SL record !SL", l_id, l_i);
	__atomic_add_fetch(&s_thdone, 1, __ATOMIC_RELEASE);
	return	NULL;
}

static	void	s_order (void)
{
char	l_path [64];
int	l_fd = s_tmpfile(l_path), l_ok, l_i;
long long l_n;
BUF	l_b;
pthread_t l_th [LRT$K_THREADS];
unsigned l_pend = 1;
long	l_last [LRT$K_THREADS];
char	*l_p;
UTIL$LOGSTAT l_st;
long	l_per = s_quick ? 2000 : 20000;

	printf("-- order and sequence numbers\n");

	__util$setlogfd(l_fd);
	CHECK( 1 & __util$logring_init(256 * 1024, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init(SEQ)");

	/* One thread, drained now and then */
	for ( l_i = 0; l_i < 30000; l_i++ )
		{
		$LOG_FAO(STS$K_INFO, "one thread record !SL", l_i);
		if ( !(l_i % 1000) )
			__util$logdrain(NULL);
		}

	/* Several threads, the main one drains */
	__atomic_store_n(&s_thgo, 0, __ATOMIC_RELEASE);
	for ( l_i = 0; l_i < LRT$K_THREADS; l_i++ )
		pthread_create(&l_th[l_i], NULL, s_thlog, (void *) (long) l_i);
	__atomic_store_n(&s_thgo, 1, __ATOMIC_RELEASE);

	/* The main thread drains while they log, as the loop of a daemon would */
	while ( LRT$K_THREADS != __atomic_load_n(&s_thdone, __ATOMIC_ACQUIRE) )
		{
		__util$logdrain(&l_pend);
		usleep(50);
		}
	for ( l_i = 0; l_i < LRT$K_THREADS; l_i++ )
		pthread_join(l_th[l_i], NULL);

	CHECK( 1 & __util$logflush(2000), "flush");
	__util$logstat(&l_st);
	CHECK( 1 & __util$logring_end(0), "logring_end()");
	__util$setlogfd(STDOUT_FILENO);

	s_readfile(l_path, &l_b);
	l_n = s_seqcheck(&l_b, -1, &l_ok);
	CHECK( l_ok, "the sequence numbers are consecutive in the file");
	CHECK( (l_n == 30000 + LRT$K_THREADS * l_per) || (l_st.lost && (l_n == 30000 + LRT$K_THREADS * l_per - (long long) l_st.lost + (long long) l_st.lossrecs)),
		"all records are there (%lld lines, lost %llu)", l_n, (unsigned long long) l_st.lost);
	CHECK( l_st.written == (uint64_t) l_n, "written %llu = lines %lld", (unsigned long long) l_st.written, l_n);

	/* The order of the records of each thread is kept */
	for ( l_i = 0; l_i < LRT$K_THREADS; l_i++ )
		l_last[l_i] = -1;
	l_ok = 1;
	for ( l_p = l_b.p; (l_p = strstr(l_p, "%LRT-I: thread ")); l_p++ )
		{
		long l_t = strtol(l_p + 15, &l_p, 10), l_r = strtol(l_p + 8, NULL, 10);

		if ( (l_t < 0) || (l_t >= LRT$K_THREADS) || (l_r <= l_last[l_t]) )
			l_ok = 0;
		else	l_last[l_t] = l_r;
		}
	CHECK( l_ok, "the records of each thread are in their order");

	close(l_fd); unlink(l_path); free(l_b.p);
}

/* ---------------------------------------------------------------- 3. overflow: the loss record */

static	void	s_overflow (void)
{
int	l_pp [2], l_ok, l_i, l_n = 20000;
READER	l_r;
UTIL$LOGSTAT l_st;
long long l_lines, l_s1 = -1, l_s2 = -1, l_cnt = -1, l_bad = -1, l_new = -1, l_lrt = -1;
char	*l_lp, *l_q;
unsigned l_pend;
int64_t	l_t0, l_max = 0;

	printf("-- a full ring, the consumer does not read: the loss record\n");

	CHECK( 0 == pipe(l_pp), "pipe()");
	s_rdstart(&l_r, l_pp[0], 0, 0);				/* It does not read until told */

	__util$setlogfd(l_pp[1]);
	CHECK( 1 & __util$logring_init(64 * 1024, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init(64 KiB)");

	for ( l_i = 0; l_i < l_n; l_i++ )
		{
		l_t0 = s_nowus();
		if ( l_i % 3 == 0 )
			$PUTMSG_FAO(LRT$_BAD, l_i, "frame");
		else if ( l_i % 3 == 1 )
			$PUTMSG_FAO(LRT$_NEW, l_i);
		else	$LOG_FAO(STS$K_INFO, "plain record !SL", l_i);
		__util$logdrain(NULL);
		l_t0 = s_nowus() - l_t0;
		if ( l_t0 > l_max )
			l_max = l_t0;
		}

	__util$logstat(&l_st);
	CHECK( l_st.lost > 0 && l_st.losspend == l_st.lost, "records lost (%llu), the loss record waits", (unsigned long long) l_st.lost);
	CHECK( l_max < 20000, "a log call and a drain with a stuck consumer: at most %lld us (limit 20000)", (long long) l_max);

	/* The consumer comes alive */
	__atomic_store_n(&l_r.go, 1, __ATOMIC_RELEASE);
	l_t0 = s_nowms();
	do	{
		__util$logdrain(&l_pend);
		usleep(500);
		}
	while ( l_pend && (s_nowms() - l_t0 < 5000) );
	CHECK( !l_pend, "all out after the consumer came alive");

	__util$logstat(&l_st);
	CHECK( 1 & __util$logring_end(0), "logring_end()");
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[1]);
	s_rdstop(&l_r);
	close(l_pp[0]);

	l_lines = s_seqcheck(&l_r.b, -1, &l_ok);
	CHECK( l_ok, "no gap in the sequence numbers: the loss record covers it");
	CHECK( l_st.lossrecs == 1, "one loss record (%llu)", (unsigned long long) l_st.lossrecs);

	if ( (l_lp = strstr(l_r.b.p, "%UTILS-W-LOGLOST, ")) )
		{
		l_cnt = strtoll(l_lp + 18, NULL, 10);
		if ( (l_q = strstr(l_lp, "seq ")) )
			{
			l_s1 = strtoll(l_q + 4, &l_q, 10);
			l_s2 = strtoll(l_q + 2, NULL, 10);
			}
		if ( (l_q = strstr(l_lp, "TFAC-BAD ")) || (l_q = strstr(l_lp, "NONAME-BAD ")) )
			l_bad = strtoll(strchr(l_q, ' ') + 1, NULL, 10);
		if ( (l_q = strstr(l_lp, "-NEW ")) )
			l_new = strtoll(l_q + 5, NULL, 10);
		if ( (l_q = strstr(l_lp, "LRT-I ")) )
			l_lrt = strtoll(l_q + 6, NULL, 10);
		printf("  %.*s\n", (int) (strchr(l_lp, '\n') - l_lp), l_lp);
		}

	CHECK( l_lp != NULL, "the loss record is in the log");
	CHECK( l_cnt == (long long) l_st.lost, "the loss record counts %lld = lost %llu", l_cnt, (unsigned long long) l_st.lost);
	CHECK( l_s2 - l_s1 + 1 == l_cnt, "its seq range %lld..%lld has %lld numbers", l_s1, l_s2, l_cnt);
	CHECK( l_bad + l_new + l_lrt == l_cnt, "the codes add up: %lld + %lld + %lld = %lld", l_bad, l_new, l_lrt, l_cnt);
	CHECK( (l_lines - 1) + l_cnt == l_n, "records written %lld + lost %lld = %d logged", l_lines - 1, l_cnt, l_n);
	CHECK( l_st.written == (uint64_t) l_lines, "written %llu = lines %lld", (unsigned long long) l_st.written, l_lines);

	free(l_r.b.p);
}

/* ---------------------------------------------------------------- 4. ERROR waits */

static	void *	s_latereader (void *a_arg)
{
READER	*l_r = a_arg;

	usleep(300000);
	__atomic_store_n(&l_r->go, 1, __ATOMIC_RELEASE);
	return	NULL;
}

static	void	s_errwait (void)
{
int	l_pp [2], l_i;
READER	l_r;
UTIL$LOGSTAT l_st;
int64_t	l_t0, l_dt;
pthread_t l_th;

	printf("-- ERROR waits for room, with a limit\n");

	CHECK( 0 == pipe(l_pp), "pipe()");
	s_rdstart(&l_r, l_pp[0], 0, 0);
	__util$setlogfd(l_pp[1]);
	CHECK( 1 & __util$logring_init(64 * 1024, UTIL$M_LOGRING_SEQ, 3000, 2000), "logring_init(wait 2000 ms)");

	for ( l_i = 0; l_i < 5000; l_i++ )
		{
		$LOG_FAO(STS$K_INFO, "filler !SL", l_i);
		__util$logdrain(NULL);
		}

	/* The consumer wakes up in 300 ms: the ERROR waits that long and goes in */
	pthread_create(&l_th, NULL, s_latereader, &l_r);
	l_t0 = s_nowms();
	$PUTMSG_FAO(LRT$_ERR, 1);
	l_dt = s_nowms() - l_t0;
	pthread_join(l_th, NULL);

	__util$logstat(&l_st);
	CHECK( l_st.waits == 1 && !l_st.waitfails, "the ERROR waited (waits %llu, timed out %llu)", (unsigned long long) l_st.waits,
		(unsigned long long) l_st.waitfails);
	CHECK( l_dt >= 200 && l_dt < 2000, "it waited for the consumer: %lld ms", (long long) l_dt);

	CHECK( 1 & __util$logflush(3000), "flush");
	CHECK( 1 & __util$logring_end(0), "logring_end()");
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[1]);
	s_rdstop(&l_r);
	close(l_pp[0]);

	CHECK( 1 == s_count(l_r.b.p, "%TFAC-E-ERR, error 1"), "the ERROR record is in the log");
	CHECK( 1 == s_count(l_r.b.p, "%UTILS-W-LOGLOST"), "the loss record of the fillers is there, before it");
	CHECK( strstr(l_r.b.p, "%UTILS-W-LOGLOST") < strstr(l_r.b.p, "%TFAC-E-ERR"), "the loss record comes first");
	free(l_r.b.p);

	/* Nobody reads at all: the ERROR waits the limit and is counted; the next one does not wait again */
	CHECK( 0 == pipe(l_pp), "pipe()");
	__util$setlogfd(l_pp[1]);
	CHECK( 1 & __util$logring_init(64 * 1024, 0, 200, 300), "logring_init(wait 300 ms)");
	for ( l_i = 0; l_i < 5000; l_i++ )
		{
		$LOG_FAO(STS$K_INFO, "filler !SL", l_i);
		__util$logdrain(NULL);
		}

	l_t0 = s_nowms();
	$PUTMSG_FAO(LRT$_ERR, 2);
	l_dt = s_nowms() - l_t0;
	CHECK( l_dt >= 250 && l_dt < 1500, "the first ERROR waited the limit: %lld ms", (long long) l_dt);

	l_t0 = s_nowms();
	$PUTMSG_FAO(LRT$_ERR, 3);
	l_dt = s_nowms() - l_t0;
	CHECK( l_dt < 50, "the second ERROR did not wait again: %lld ms", (long long) l_dt);

	__util$logstat(&l_st);
	CHECK( l_st.waits == 1 && l_st.waitfails == 1, "waits %llu, timed out %llu", (unsigned long long) l_st.waits, (unsigned long long) l_st.waitfails);

	{
	UTIL$LOGSTAT	l_s0;

	__util$logstat(&l_s0);
	l_t0 = s_nowms();
	CHECK( UTIL$_LOGTMO == __util$logring_end(0), "logring_end() with a stuck consumer: LOGTMO");
	l_dt = s_nowms() - l_t0;
	CHECK( l_dt < 1000, "... within the limit: %lld ms", (long long) l_dt);

	__util$logstat(&l_st);
	CHECK( l_st.wrfailpend > 0, "what was left is counted as not written (%llu)", (unsigned long long) l_st.wrfailpend);
	CHECK( l_st.accepted == l_st.written + l_st.ringfail + l_st.pending,
		"accepted %llu = written %llu + ringfail %llu + pending %llu", (unsigned long long) l_st.accepted,
		(unsigned long long) l_st.written, (unsigned long long) l_st.ringfail, (unsigned long long) l_st.pending);
	CHECK( l_st.lost == l_s0.lost && l_st.lost > 0, "the lost records stay apart (%llu)", (unsigned long long) l_st.lost);
	}

	/* The summary of it goes out with the next record written: drain the pipe, it has room */
	{
	char	l_buf [65536];
	BUF	l_b = {0};

	fcntl(l_pp[0], F_SETFL, O_NONBLOCK);
	while ( 0 < read(l_pp[0], l_buf, sizeof(l_buf)) )
		;
	$LOG_FAO(STS$K_INFO, "after the end");
	while ( 0 < (l_i = (int) read(l_pp[0], l_buf, sizeof(l_buf))) )
		s_bufadd(&l_b, l_buf, (size_t) l_i);
	CHECK( l_b.p && strstr(l_b.p, "after the end") && strstr(l_b.p, "%UTILS-W-LOGWRERR, "), "the summary follows the next record:\n%s",
		l_b.p ? l_b.p : "");
	free(l_b.p);
	}

	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[1]);
	close(l_pp[0]);
}

/* ---------------------------------------------------------------- 5. partial writes and the kinds of descriptors */

static	void	s_kinds (void)
{
int	l_sp [2], l_pp [2], l_fd, l_ok, l_i, l_sz = 4096, l_n = 5000;
READER	l_r;
UTIL$LOGSTAT l_st;
char	l_path [64];
BUF	l_b;
unsigned l_pend;
int64_t	l_t0;

	printf("-- partial writes; socketpair, pipe, file, /dev/null\n");

	/* A socket with a small send buffer and a slow reader: partial writes, resumed */
	CHECK( 0 == socketpair(AF_UNIX, SOCK_STREAM, 0, l_sp), "socketpair()");
	setsockopt(l_sp[1], SOL_SOCKET, SO_SNDBUF, &l_sz, sizeof(l_sz));
	s_rdstart(&l_r, l_sp[0], 1, 400000);
	__util$setlogfd(l_sp[1]);
	CHECK( 1 & __util$logring_init(4 * 1024 * 1024, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init(4 MiB)");
	for ( l_i = 0; l_i < l_n; l_i++ )
		{
		$LOG_FAO(STS$K_INFO, "socket record !SL with some text to make it longer !AZ", l_i, "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx");
		__util$logdrain(NULL);
		}
	l_t0 = s_nowms();
	do	{
		__util$logdrain(&l_pend);
		usleep(1000);
		}
	while ( l_pend && (s_nowms() - l_t0 < 20000) );
	__util$logstat(&l_st);
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	shutdown(l_sp[1], SHUT_WR);
	s_rdstop(&l_r);
	close(l_sp[0]); close(l_sp[1]);
	CHECK( s_seqcheck(&l_r.b, -1, &l_ok) == l_n && l_ok, "socket: %d records whole and in order", l_n);
	CHECK( l_st.partial > 0, "socket: partial writes happened and were resumed (%llu)", (unsigned long long) l_st.partial);
	CHECK( !l_st.lost, "socket: none lost (%llu)", (unsigned long long) l_st.lost);
	free(l_r.b.p);

	/* A pipe with a fast reader */
	CHECK( 0 == pipe(l_pp), "pipe()");
	s_rdstart(&l_r, l_pp[0], 1, 0);
	__util$setlogfd(l_pp[1]);
	CHECK( 1 & __util$logring_init(0, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init()");
	for ( l_i = 0; l_i < l_n; l_i++ )
		{
		$LOG_FAO(STS$K_INFO, "pipe record !SL", l_i);
		if ( !(l_i % 100) )
			__util$logdrain(NULL);
		}
	CHECK( 1 & __util$logflush(5000), "pipe: flush");
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[1]);
	s_rdstop(&l_r);
	close(l_pp[0]);
	CHECK( s_seqcheck(&l_r.b, -1, &l_ok) == l_n && l_ok, "pipe: %d records whole and in order", l_n);
	free(l_r.b.p);

	/* A pipe replaced behind the log descriptor by dup2(), no __util$setlogfd(): the records go to the new one */
	{
	int	l_pa [2], l_pb [2], l_lfd;
	READER	l_ra, l_rb;

	CHECK( 0 == pipe(l_pa) && 0 == pipe(l_pb), "pipe() x 2");
	s_rdstart(&l_ra, l_pa[0], 1, 0);
	s_rdstart(&l_rb, l_pb[0], 1, 0);
	l_lfd = dup(l_pa[1]);
	__util$setlogfd(l_lfd);
	CHECK( 1 & __util$logring_init(0, 0, 0, 0), "logring_init()");
	$LOG_FAO(STS$K_INFO, "into pipe A");
	CHECK( 1 & __util$logflush(2000), "flush to A");
	dup2(l_pb[1], l_lfd);
	$LOG_FAO(STS$K_INFO, "into pipe B");
	CHECK( 1 & __util$logflush(2000), "flush to B");
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_lfd); close(l_pa[1]); close(l_pb[1]);
	s_rdstop(&l_ra);
	s_rdstop(&l_rb);
	close(l_pa[0]); close(l_pb[0]);
	CHECK( l_ra.b.p && strstr(l_ra.b.p, "into pipe A") && !strstr(l_ra.b.p, "into pipe B"), "A got its record only");
	CHECK( l_rb.b.p && strstr(l_rb.b.p, "into pipe B"), "B got the record after the dup2()");
	free(l_ra.b.p); free(l_rb.b.p);
	}

	/* A file */
	l_fd = s_tmpfile(l_path);
	__util$setlogfd(l_fd);
	CHECK( 1 & __util$logring_init(0, UTIL$M_LOGRING_SEQ | UTIL$M_LOGRING_USEC, 0, 0), "logring_init(SEQ, USEC)");
	for ( l_i = 0; l_i < l_n; l_i++ )
		$LOG_FAO(STS$K_INFO, "file record !SL", l_i);
	CHECK( 1 & __util$logflush(5000), "file: flush");
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	s_readfile(l_path, &l_b);
	CHECK( s_seqcheck(&l_b, -1, &l_ok) == l_n && l_ok, "file: %d records whole and in order", l_n);
	CHECK( l_b.len > 30 && l_b.p[26] == ' ' && l_b.p[23] != ' ', "USEC: six digits of the fraction ('%.30s')", l_b.p);
	close(l_fd); unlink(l_path); free(l_b.p);

	/* /dev/null */
	l_fd = open("/dev/null", O_WRONLY);
	__util$setlogfd(l_fd);
	CHECK( 1 & __util$logring_init(0, 0, 0, 0), "logring_init()");
	for ( l_i = 0; l_i < l_n; l_i++ )
		$LOG_FAO(STS$K_INFO, "null record !SL", l_i);
	CHECK( 1 & __util$logflush(5000), "/dev/null: flush");
	__util$logstat(&l_st);
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_fd);
	CHECK( l_st.written == (uint64_t) l_n, "/dev/null: %llu written", (unsigned long long) l_st.written);
}

/* ---------------------------------------------------------------- 6. a slow consumer does not hold the caller */

static	void	s_slow (void)
{
int	l_pp [2], l_i, l_n = 3000;
READER	l_r;
UTIL$LOGSTAT l_st;
int64_t	l_t0, l_dt, l_max = 0, l_dmax = 0;
long long l_cnt = 0;
char	*l_lp;
int	l_ok;

	printf("-- a slow consumer (11.5 kB/s): the caller is not held\n");

	CHECK( 0 == pipe(l_pp), "pipe()");
	s_rdstart(&l_r, l_pp[0], 1, 11520);
	__util$setlogfd(l_pp[1]);
	CHECK( 1 & __util$logring_init(64 * 1024, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init(64 KiB)");

	for ( l_i = 0; l_i < l_n; l_i++ )
		{
		l_t0 = s_nowus();
		$LOG_FAO(STS$K_INFO, "slow consumer record !SL", l_i);
		l_dt = s_nowus() - l_t0;
		l_max = $MAX(l_max, l_dt);

		l_t0 = s_nowus();
		__util$logdrain(NULL);
		l_dt = s_nowus() - l_t0;
		l_dmax = $MAX(l_dmax, l_dt);
		}

	CHECK( l_max < 20000, "the longest log call: %lld us", (long long) l_max);
	CHECK( l_dmax < 20000, "the longest drain: %lld us", (long long) l_dmax);
	printf("  the longest log call %lld us, the longest drain %lld us\n", (long long) l_max, (long long) l_dmax);

	__util$logstat(&l_st);
	__atomic_store_n(&l_r.rate, 0, __ATOMIC_RELAXED);	/* Speed up the end	*/
	CHECK( 1 & __util$logflush(20000), "flush");
	__util$logstat(&l_st);
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[1]);
	s_rdstop(&l_r);
	close(l_pp[0]);

	for ( l_lp = l_r.b.p; (l_lp = strstr(l_lp, "%UTILS-W-LOGLOST, ")); l_lp += 18 )
		l_cnt += strtoll(l_lp + 18, NULL, 10);		/* Every loss episode, a slow machine may have several	*/
	CHECK( (s_seqcheck(&l_r.b, -1, &l_ok) - (long long) l_st.lossrecs + l_cnt == l_n) && l_ok, "written + lost = logged, no gaps (lost %lld)", l_cnt);
	free(l_r.b.p);
}

/* ---------------------------------------------------------------- 6a. a terminal nobody reads (as one stopped by ^S) */

static	void	s_tty (void)
{
int	l_m, l_s, l_i, l_n = 5000;
int64_t	l_t0, l_dt, l_max = 0;
long long l_cnt = 0;
const char *l_lp;
UTIL$LOGSTAT l_st;
READER	l_r;

	printf("-- a terminal which is not read: the caller and the drain are not held\n");

	if ( (0 > (l_m = posix_openpt(O_RDWR | O_NOCTTY))) || grantpt(l_m) || unlockpt(l_m) || (0 > (l_s = open(ptsname(l_m), O_WRONLY | O_NOCTTY))) )
		{
		printf("  no pseudo-terminal here, skipped\n");
		return;
		}

	__util$setlogfd(l_s);
	CHECK( 1 & __util$logring_init(64 * 1024, 0, 0, 0), "logring_init(64 KiB)");
	for ( l_i = 0; l_i < l_n; l_i++ )
		{
		l_t0 = s_nowus();
		$LOG_FAO(STS$K_INFO, "terminal record !SL", l_i);
		__util$logdrain(NULL);
		l_dt = s_nowus() - l_t0;
		l_max = $MAX(l_max, l_dt);
		}
	CHECK( l_max < 20000, "a log call and a drain: at most %lld us", (long long) l_max);

	__util$logstat(&l_st);
	CHECK( l_st.lost > 0, "records were counted as lost (%llu)", (unsigned long long) l_st.lost);

	s_rdstart(&l_r, l_m, 1, 0);
	CHECK( 1 & __util$logflush(5000), "flush once the terminal is read");
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_s);
	s_rdstop(&l_r);
	close(l_m);
	for ( l_lp = l_r.b.p ? l_r.b.p : ""; (l_lp = strstr(l_lp, "%UTILS-W-LOGLOST, ")); l_lp += 18 )
		l_cnt += strtoll(l_lp + 18, NULL, 10);		/* Every loss episode: the pty frees room asynchronously,
								** on a busy machine the ring drains in the loop and fills again	*/
	CHECK( 1 <= s_count(l_r.b.p, "%UTILS-W-LOGLOST") && l_cnt == (long long) l_st.lost,
		"the loss records came out on the terminal (%u), they count %lld = lost %llu",
		s_count(l_r.b.p, "%UTILS-W-LOGLOST"), l_cnt, (unsigned long long) l_st.lost);
	free(l_r.b.p);
}

/* ---------------------------------------------------------------- 7. fork() */

static	void	s_fork (void)
{
char	l_path [64];
int	l_fd = s_tmpfile(l_path), l_st, l_i;
pid_t	l_pid;
BUF	l_b;

	printf("-- fork(): the child drops the records of the parent\n");

	__util$setlogfd(l_fd);
	CHECK( 1 & __util$logring_init(0, 0, 0, 0), "logring_init()");
	for ( l_i = 0; l_i < 100; l_i++ )
		$LOG_FAO(STS$K_INFO, "parent record !SL", l_i);

	if ( 0 == (l_pid = fork()) )
		{
		UTIL$LOGSTAT l_cst;

		__util$logstat(&l_cst);
		$LOG_FAO(STS$K_INFO, "child record, ring !UL", l_cst.active);
		__util$logflush(100);
		_exit(0);
		}

	waitpid(l_pid, &l_st, 0);
	CHECK( 1 & __util$logflush(2000), "flush");
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);

	s_readfile(l_path, &l_b);
	CHECK( 100 == s_count(l_b.p, "parent record "), "the parent's records are there once (%u)", s_count(l_b.p, "parent record "));
	CHECK( 1 == s_count(l_b.p, "child record, ring 0"), "the child logged synchronously");
	CHECK( strstr(l_b.p, "child record") < strstr(l_b.p, "parent record 0"), "the child's record came first (the parent's waited in its ring)");
	close(l_fd); unlink(l_path); free(l_b.p);
}

/* ---------------------------------------------------------------- 8. exit */

static	void	s_exit (void)
{
int	l_pp [2], l_st, l_i;
pid_t	l_pid;
int64_t	l_t0, l_dt;
READER	l_r;

	printf("-- exit(): the flush is bounded with a hung consumer, complete with a live one\n");

	/* Hung: nobody reads the pipe */
	CHECK( 0 == pipe(l_pp), "pipe()");
	l_t0 = s_nowms();
	if ( 0 == (l_pid = fork()) )
		{
		close(l_pp[0]);
		__util$setlogfd(l_pp[1]);
		__util$logring_init(0, 0, 400, 0);
		for ( l_i = 0; l_i < 5000; l_i++ )
			$LOG_FAO(STS$K_INFO, "exit record !SL with a longer text to fill the pipe up", l_i);
		exit(0);
		}
	waitpid(l_pid, &l_st, 0);
	l_dt = s_nowms() - l_t0;
	CHECK( WIFEXITED(l_st), "the child exited");
	CHECK( l_dt >= 300 && l_dt < 2000, "within the exit limit (400 ms): %lld ms", (long long) l_dt);
	close(l_pp[0]); close(l_pp[1]);

	/* Live: all records arrive, though the child never drained */
	CHECK( 0 == pipe(l_pp), "pipe()");
	s_rdstart(&l_r, l_pp[0], 1, 0);
	if ( 0 == (l_pid = fork()) )
		{
		close(l_pp[0]);
		__util$setlogfd(l_pp[1]);
		__util$logring_init(0, UTIL$M_LOGRING_SEQ, 0, 0);
		for ( l_i = 0; l_i < 5000; l_i++ )
			$LOG_FAO(STS$K_INFO, "exit record !SL", l_i);
		exit(0);
		}
	close(l_pp[1]);
	waitpid(l_pid, &l_st, 0);
	s_rdstop(&l_r);
	close(l_pp[0]);
	{
	int	l_ok;
	CHECK( 5000 == s_seqcheck(&l_r.b, -1, &l_ok) && l_ok, "all 5000 records arrived at the exit");
	}
	free(l_r.b.p);

	/* FATAL flushes everything at once */
	CHECK( 0 == pipe(l_pp), "pipe()");
	s_rdstart(&l_r, l_pp[0], 1, 0);
	__util$setlogfd(l_pp[1]);
	__util$logring_init(0, 0, 0, 0);
	for ( l_i = 0; l_i < 1000; l_i++ )
		$LOG_FAO(STS$K_INFO, "before fatal !SL", l_i);
	$LOG_FAO(STS$K_FATAL, "the fatal record");
	{
	unsigned l_pend = 99;
	__util$logfd(NULL, &l_pend);
	CHECK( 0 == l_pend, "nothing waits after a FATAL record (%u)", l_pend);
	}
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[1]);
	s_rdstop(&l_r);
	close(l_pp[0]);
	CHECK( 1000 == s_count(l_r.b.p, "before fatal") && strstr(l_r.b.p, "%LRT-F:") && strstr(l_r.b.p, "the fatal record"), "FATAL: all records out");
	free(l_r.b.p);
}

/* ---------------------------------------------------------------- 9. a record cut at 2047 octets is marked */

static	void	s_cut (int a_ring)
{
char	l_path [64], l_big [3000], l_body [2040], *l_p, *l_e;
int	l_fd = s_tmpfile(l_path), l_lines = 0, l_marked = 0;
BUF	l_b;

	printf("-- a record cut at 2047 octets is marked (ring %s)\n", a_ring ? "on" : "off");

	memset(l_big, 'x', sizeof(l_big) - 1);
	l_big[sizeof(l_big) - 1] = '\0';
	memset(l_body, 'y', sizeof(l_body) - 1);
	l_body[sizeof(l_body) - 1] = '\0';

	__util$setlogfd(l_fd);
	if ( a_ring )
		__util$logring_init(0, 0, 0, 0);

	$LOG(STS$K_INFO, "%s", l_big);
	$LOG_FAO(STS$K_INFO, "!AZ", l_big);
	__util$log("LRT", STS$K_INFO, "%s", l_big);
	__util$log_fao("LRT", STS$K_INFO, "!AZ", 1, (fao_prm_t) (uintptr_t) l_body);	/* The body fits FAO, not the record	*/
	$PUTMSG_FAO(LRT$_LONG, l_body);
	__util$putmsg_fao(LRT$_LONG, 1, (fao_prm_t) (uintptr_t) l_body);
	$TRACE("%s", l_big);
	__util$out("%s", l_big);

	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);

	s_readfile(l_path, &l_b);
	for ( l_p = l_b.p; l_p && *l_p; l_p = l_e + 1 )
		{
		if ( !(l_e = strchr(l_p, '\n')) )
			break;
		l_lines++;
		if ( (l_e - l_p >= 9) && (!strncmp(l_e - 9, " [BUFOVF]", 9) || !strncmp(l_e - 13, " [FAO BUFOVF]", 13)) )
			l_marked++;
		else	printf("  not marked: %.40s ... %.40s\n", l_p, l_e - 40);
		CHECK( (l_e - l_p + 1) <= 2048, "a record of at most 2048 octets with its LF (%ld)", (long) (l_e - l_p + 1));
		}
#ifdef	NDEBUG
	CHECK( l_lines == 7 && l_marked == 7, "7 records cut, all marked (%d, %d)", l_lines, l_marked);
#else
	CHECK( l_lines == 8 && l_marked == 8, "8 records cut, all marked (%d, %d)", l_lines, l_marked);
#endif
	CHECK( !memchr(l_b.p, '\0', l_b.len), "no NUL octet in the log");
	close(l_fd); unlink(l_path); free(l_b.p);
}

/* ---------------------------------------------------------------- 10. failed writes: counted and summarised */

static	void	s_wrfail (void)
{
int	l_pp [2], l_i, l_n = 3000, l_ok;
char	l_buf [65536], *l_lp, l_path [64];
BUF	l_b = {0}, l_f;
long long l_got = 0, l_cnt = -1, l_s1 = -1, l_s2 = -1;
UTIL$LOGSTAT l_st0, l_st;
int	l_fd;

	printf("-- failed writes are counted and summarised (ring off, then on)\n");

	/* Ring off: a non-blocking pipe nobody reads - EAGAIN */
	CHECK( 0 == pipe(l_pp), "pipe()");
	fcntl(l_pp[1], F_SETFL, O_NONBLOCK);
	fcntl(l_pp[0], F_SETFL, O_NONBLOCK);
	__util$logstat(&l_st0);
	__util$setlogfd(l_pp[1]);
	for ( l_i = 0; l_i < l_n; l_i++ )
		$LOG_FAO(STS$K_INFO, "sync record !SL", l_i);

	while ( 0 < (l_i = (int) read(l_pp[0], l_buf, sizeof(l_buf))) )
		s_bufadd(&l_b, l_buf, (size_t) l_i);
	$LOG_FAO(STS$K_INFO, "the consumer is back");
	while ( 0 < (l_i = (int) read(l_pp[0], l_buf, sizeof(l_buf))) )
		s_bufadd(&l_b, l_buf, (size_t) l_i);
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[0]); close(l_pp[1]);

	__util$logstat(&l_st);
	l_got = s_count(l_b.p, "sync record ");
	if ( (l_lp = strstr(l_b.p, "%UTILS-W-LOGWRERR, ")) )
		{
		l_cnt = strtoll(l_lp + 19, NULL, 10);
		printf("  %.*s\n", (int) (strchr(l_lp, '\n') - l_lp), l_lp);
		}
	CHECK( l_lp && strstr(l_b.p, "the consumer is back") < l_lp, "the summary follows the first record written");
	CHECK( l_got + l_cnt == l_n, "written %lld + not written %lld = %d", l_got, l_cnt, l_n);
	CHECK( l_st.wrfail - l_st0.wrfail == (uint64_t) l_cnt && !l_st.wrfailpend, "the counters agree (%llu)",
		(unsigned long long) (l_st.wrfail - l_st0.wrfail));
	{
	char	l_exp [64];

	snprintf(l_exp, sizeof(l_exp), "errno %d first, %d last", EAGAIN, EAGAIN);
	CHECK( l_lp && strstr(l_lp, l_exp), "the errno is EAGAIN (%s)", l_exp);
	}
	free(l_b.p);

	/* Ring on: the reader is gone - EPIPE; then a file: the summary with the seq range goes first */
	signal(SIGPIPE, SIG_IGN);
	CHECK( 0 == pipe(l_pp), "pipe()");
	close(l_pp[0]);
	__util$setlogfd(l_pp[1]);
	CHECK( 1 & __util$logring_init(0, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init(SEQ)");
	for ( l_i = 0; l_i < 10; l_i++ )
		$LOG_FAO(STS$K_INFO, "into a broken pipe !SL", l_i);
	__util$logdrain(NULL);

	l_fd = s_tmpfile(l_path);
	__util$setlogfd(l_fd);
	$LOG_FAO(STS$K_INFO, "into the file");
	CHECK( 1 & __util$logflush(1000), "flush");
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[1]);
	signal(SIGPIPE, SIG_DFL);

	s_readfile(l_path, &l_f);
	l_cnt = -1;
	if ( (l_lp = strstr(l_f.p, "%UTILS-W-LOGWRERR, ")) )
		{
		l_cnt = strtoll(l_lp + 19, NULL, 10);
		if ( (l_lp = strstr(l_lp, "seq ")) )
			{
			l_s1 = strtoll(l_lp + 4, &l_lp, 10);
			l_s2 = strtoll(l_lp + 2, NULL, 10);
			}
		}
	printf("  %s", l_f.p);
	CHECK( l_cnt == 10 && l_s2 - l_s1 == 9, "10 records not written, a range of 10 numbers (%lld, %lld..%lld)", l_cnt, l_s1, l_s2);
	CHECK( strstr(l_f.p, "%UTILS-W-LOGWRERR") > strstr(l_f.p, "into the file"), "the summary follows the first record written");
	CHECK( s_seqcheck(&l_f, -1, &l_ok) == 2 && l_ok && s_seqof(l_f.p) == l_s2 + 1, "the record and the summary continue the numbering");
	{
	char	l_exp [64];

	snprintf(l_exp, sizeof(l_exp), "errno %d first, %d last", EPIPE, EPIPE);
	CHECK( strstr(l_f.p, l_exp) != NULL, "the errno is EPIPE (%s)", l_exp);
	}
	close(l_fd); unlink(l_path); free(l_f.p);
}


/* ---------------------------------------------------------------- 11. the critic's cases (TheWorks 50-3 review) */

/* dup2() over the log descriptor: a socket replaced by a file, a file replaced by a pipe */
static	void	s_dup2 (void)
{
int	l_sp [2], l_pp [2], l_fd, l_lfd, l_ok;
char	l_path [64], l_buf [4096];
BUF	l_b;
READER	l_r;
UTIL$LOGSTAT l_s0, l_st;

	printf("-- dup2() over the log descriptor: socket -> file, file -> pipe\n");

	CHECK( 0 == socketpair(AF_UNIX, SOCK_STREAM, 0, l_sp), "socketpair()");
	l_lfd = dup(l_sp[0]);
	__util$setlogfd(l_lfd);
	__util$logstat(&l_s0);
	CHECK( 1 & __util$logring_init(0, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init()");
	$LOG_FAO(STS$K_INFO, "to the socket");
	__util$logdrain(NULL);
	CHECK( 0 < read(l_sp[1], l_buf, sizeof(l_buf)), "the socket got its record");
	l_fd = s_tmpfile(l_path);
	dup2(l_fd, l_lfd);
	for ( int i = 0; i < 5; i++ )
		$LOG_FAO(STS$K_INFO, "to the file !SL", i);
	CHECK( 1 & __util$logflush(1000), "flush to the file");
	__util$logstat(&l_st);
	CHECK( l_st.wrfail == l_s0.wrfail, "nothing failed (%llu)", (unsigned long long) (l_st.wrfail - l_s0.wrfail));
	s_readfile(l_path, &l_b);
	CHECK( 5 == s_seqcheck(&l_b, -1, &l_ok) && l_ok, "the file has its 5 records");
	free(l_b.p);

	/* the file replaced by a pipe nobody reads yet: the drain must not block */
	CHECK( 0 == pipe(l_pp), "pipe()");
	s_rdstart(&l_r, l_pp[0], 0, 0);
	dup2(l_pp[1], l_lfd);
	for ( int i = 0; i < 2000; i++ )
		$LOG_FAO(STS$K_INFO, "to the pipe !SL !AZ", i, "........................................................................");
	{
	int64_t l_t0 = s_nowms();

	__util$logdrain(NULL);
	CHECK( s_nowms() - l_t0 < 500, "the drain into a full pipe did not block (%lld ms)", (long long) (s_nowms() - l_t0));
	}
	__atomic_store_n(&l_r.go, 1, __ATOMIC_RELEASE);
	CHECK( 1 & __util$logflush(5000), "flush once the pipe is read");
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_lfd); close(l_pp[1]); close(l_sp[0]); close(l_sp[1]); close(l_fd); unlink(l_path);
	s_rdstop(&l_r);
	close(l_pp[0]);
	CHECK( 2000 == s_seqcheck(&l_r.b, -1, &l_ok) && l_ok, "the pipe got all 2000 records, in order");
	free(l_r.b.p);
}

/* A pipe somebody else made non-blocking: whole records only, another writer never lands inside one */
static	void	s_nbpipe (void)
{
int	l_pp [2], l_i, l_bad = 0, l_lines = 0;
char	l_fill [14000], l_buf [16384], *l_p, *l_e;
BUF	l_b = {0};

	printf("-- a non-blocking pipe: records are not torn by another writer\n");

	CHECK( 0 == pipe(l_pp), "pipe()");
	fcntl(l_pp[1], F_SETFL, O_NONBLOCK);
#ifdef	F_SETPIPE_SZ
	fcntl(l_pp[1], F_SETPIPE_SZ, 16384);
#endif
	memset(l_fill, 'x', sizeof(l_fill));
	l_fill[sizeof(l_fill) - 1] = '\n';
	CHECK( (ssize_t) sizeof(l_fill) == write(l_pp[1], l_fill, sizeof(l_fill)), "the filler");

	__util$setlogfd(l_pp[1]);
	CHECK( 1 & __util$logring_init(0, 0, 0, 0), "logring_init()");
	for ( l_i = 0; l_i < 400; l_i++ )
		$LOG_FAO(STS$K_INFO, "record !SL of the ring ...........", l_i);
	__util$logdrain(NULL);

	/* The consumer and another writer take turns */
	for ( l_i = 0; l_i < 50; l_i++ )
		{
		ssize_t	l_n = read(l_pp[0], l_buf, sizeof(l_buf));

		if ( l_n > 0 )
			s_bufadd(&l_b, l_buf, (size_t) l_n);
		CHECK( 20 == write(l_pp[1], "OTHER WRITER RECORD\n", 20), "the other writer's record");
		__util$logdrain(NULL);
		}
	__util$logflush(100);
	fcntl(l_pp[0], F_SETFL, O_NONBLOCK);
	for ( ;; )
		{
		ssize_t	l_n = read(l_pp[0], l_buf, sizeof(l_buf));

		if ( l_n <= 0 )
			{
			unsigned l_pend;

			__util$logdrain(&l_pend);
			if ( !l_pend )
				break;
			continue;
			}
		s_bufadd(&l_b, l_buf, (size_t) l_n);
		}
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[0]); close(l_pp[1]);

	for ( l_p = l_b.p; l_p && (l_e = strchr(l_p, '\n')); l_p = l_e + 1 )
		{
		size_t	l_ll = (size_t) (l_e - l_p);

		if ( (l_ll == 19) && !strncmp(l_p, "OTHER WRITER RECORD", 19) )
			continue;
		if ( (l_ll == sizeof(l_fill) - 1) || (l_ll && (l_p[0] == 'x')) )
			continue;
		l_lines++;
		if ( !strstr(l_p, "of the ring ...........") || (l_p[2] != '-') )
			l_bad++;
		}
	CHECK( l_lines == 400 && !l_bad, "400 whole records (%d lines, %d torn)", l_lines, l_bad);
	free(l_b.p);
}

/* A record written in part, then a failure (the file size limit): the line is ended before the next record */
static	void	s_torn (int a_ring)
{
char	l_path [64];
int	l_fd = s_tmpfile(l_path), l_ok = 1;
struct rlimit l_rl;
BUF	l_b;
char	*l_p, *l_e;

	printf("-- a torn line (RLIMIT_FSIZE) is ended before the next record (ring %s)\n", a_ring ? "on" : "off");

	signal(SIGXFSZ, SIG_IGN);
	__util$setlogfd(l_fd);
	if ( a_ring )
		__util$logring_init(0, UTIL$M_LOGRING_SEQ, 0, 0);
	getrlimit(RLIMIT_FSIZE, &l_rl);
	l_rl.rlim_cur = 60;
	setrlimit(RLIMIT_FSIZE, &l_rl);
	$LOG_FAO(STS$K_INFO, "the first record, cut by the file size limit after 60 octets ...........");
	__util$logdrain(NULL);
	l_rl.rlim_cur = l_rl.rlim_max;
	setrlimit(RLIMIT_FSIZE, &l_rl);
	$LOG_FAO(STS$K_INFO, "the second record");
	__util$logdrain(NULL);
	$LOG_FAO(STS$K_INFO, "the third record");
	__util$logflush(500);
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	signal(SIGXFSZ, SIG_DFL);

	s_readfile(l_path, &l_b);
	/* Every line but the first (the torn one) starts with a date */
	for ( l_p = l_b.p; l_p && (l_e = strchr(l_p, '\n')); l_p = l_e + 1 )
		if ( (l_p != l_b.p) && ((l_p[2] != '-') || (l_p[5] != '-')) )
			l_ok = 0;
	CHECK( l_ok, "no record glued onto the torn line:\n%s", l_b.p);
	CHECK( 1 == s_count(l_b.p, "%UTILS-W-LOGWRERR, 1 record(s)"), "the torn record is reported");
	CHECK( strstr(l_b.p, "the second record") && strstr(l_b.p, "the third record"), "the records after it are there");
	close(l_fd); unlink(l_path); free(l_b.p);
}

/* The write-failure summary is a ring record: its number is in the order of the log, also behind more than one buffer */
static	void	s_sumorder (void)
{
char	l_path [64];
int	l_pp [2], l_fd, l_ok, l_i;
BUF	l_b;

	printf("-- the write-failure summary keeps the order of the sequence numbers\n");

	signal(SIGPIPE, SIG_IGN);
	CHECK( 0 == pipe(l_pp), "pipe()");
	close(l_pp[0]);
	__util$setlogfd(l_pp[1]);
	CHECK( 1 & __util$logring_init(4 << 20, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init(4 MiB)");
	for ( l_i = 0; l_i < 3; l_i++ )
		$LOG_FAO(STS$K_INFO, "lost !SL", l_i);
	__util$logdrain(NULL);
	l_fd = s_tmpfile(l_path);
	__util$setlogfd(l_fd);
	for ( l_i = 0; l_i < 5000; l_i++ )
		$LOG_FAO(STS$K_INFO, "record !SL", l_i);
	CHECK( 1 & __util$logflush(2000), "flush");
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[1]);
	signal(SIGPIPE, SIG_DFL);

	s_readfile(l_path, &l_b);
	CHECK( 5001 == s_seqcheck(&l_b, -1, &l_ok) && l_ok, "5000 records and the summary, the numbers in order");
	CHECK( 1 == s_count(l_b.p, "%UTILS-W-LOGWRERR, 3 record(s)"), "one summary of the 3 records");
	close(l_fd); unlink(l_path); free(l_b.p);
}

/* fork(): the child does not report the failed writes of the parent */
static	void	s_forksum (void)
{
char	l_path [64];
int	l_pp [2], l_fd, l_st;
BUF	l_b;

	printf("-- fork(): the child does not repeat the parent's write-failure summary\n");

	signal(SIGPIPE, SIG_IGN);
	CHECK( 0 == pipe(l_pp), "pipe()");
	close(l_pp[0]);
	__util$setlogfd(l_pp[1]);
	$LOG_FAO(STS$K_INFO, "lost before the fork");
	l_fd = s_tmpfile(l_path);
	__util$setlogfd(l_fd);
	if ( !fork() )
		{
		$LOG_FAO(STS$K_INFO, "the child");
		_exit(0);
		}
	wait(&l_st);
	$LOG_FAO(STS$K_INFO, "the parent");
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[1]);
	signal(SIGPIPE, SIG_DFL);

	s_readfile(l_path, &l_b);
	CHECK( 1 == s_count(l_b.p, "%UTILS-W-LOGWRERR"), "one summary, the parent's:\n%s", l_b.p);
	CHECK( strstr(l_b.p, "the parent") < strstr(l_b.p, "%UTILS-W-LOGWRERR"), "after the parent's record");
	close(l_fd); unlink(l_path); free(l_b.p);
}

/* Threads which log ERROR records into a full ring while the consumer stops and goes on: the stuck flag (TSan) */
static	volatile int	s_stop;
static	int		s_stpp [2];

static	void *	s_errprod (void *a_arg)
{
long	l_i = 0;

	(void) a_arg;
	while ( !__atomic_load_n(&s_stop, __ATOMIC_ACQUIRE) )
		{
		$LOG_FAO((l_i % 50) ? STS$K_INFO : STS$K_ERROR, "producer record !SL ..............................", l_i);
		l_i++;
		}
	return	NULL;
}

static	void *	s_onoffreader (void *a_arg)
{
char	l_buf [8192];
int	l_k = 0;

	(void) a_arg;
	while ( !__atomic_load_n(&s_stop, __ATOMIC_ACQUIRE) )
		{
		if ( (l_k++ % 120) >= 100 )			/* 100 ms stopped (an ERROR waits 20 ms), then 20 ms reading	*/
			while ( 0 < read(s_stpp[0], l_buf, sizeof(l_buf)) )
				;
		usleep(1000);
		}
	return	NULL;
}

static	void	s_stuckmt (void)
{
pthread_t	l_th [3];
UTIL$LOGSTAT	l_s0, l_st;
int		l_i, l_n = s_quick ? 100 : 300;
char		l_buf [8192];

	printf("-- ERROR records of several threads, the consumer stops and goes on\n");

	CHECK( 0 == pipe(s_stpp), "pipe()");
	fcntl(s_stpp[0], F_SETFL, O_NONBLOCK);
	__util$setlogfd(s_stpp[1]);
	__util$logstat(&l_s0);
	CHECK( 1 & __util$logring_init(64 * 1024, 0, 100, 20), "logring_init(64 KiB, wait 20 ms)");
	__atomic_store_n(&s_stop, 0, __ATOMIC_RELEASE);
	pthread_create(&l_th[0], NULL, s_errprod, NULL);
	pthread_create(&l_th[1], NULL, s_errprod, NULL);
	pthread_create(&l_th[2], NULL, s_onoffreader, NULL);
	for ( l_i = 0; l_i < l_n; l_i++ )
		{
		__util$logdrain(NULL);
		usleep(1000);
		}
	__atomic_store_n(&s_stop, 1, __ATOMIC_RELEASE);
	for ( l_i = 0; l_i < 3; l_i++ )
		pthread_join(l_th[l_i], NULL);

	while ( 0 < read(s_stpp[0], l_buf, sizeof(l_buf)) )
		;
	__util$logstat(&l_st);
	CHECK( l_st.waits > 0 && l_st.waitfails > 0, "ERROR records waited, some timed out (%llu, %llu)",
		(unsigned long long) l_st.waits, (unsigned long long) l_st.waitfails);
	__util$logring_end(10);
	__util$logstat(&l_st);
	CHECK( l_st.accepted == l_st.written + l_st.ringfail + l_st.pending,
		"accepted %llu = written %llu + ringfail %llu + pending %llu", (unsigned long long) l_st.accepted,
		(unsigned long long) l_st.written, (unsigned long long) l_st.ringfail, (unsigned long long) l_st.pending);
	__util$setlogfd(STDOUT_FILENO);
	close(s_stpp[0]); close(s_stpp[1]);
}

/* The loss record at its longest: 10 codes with names cut at 63 octets, the 8 most frequent and "others": the sum holds */
static	void	s_lossworst (void)
{
int	l_pp [2], l_i, l_n = 12000;
READER	l_r;
UTIL$LOGSTAT l_st;
char	*l_lp, *l_q, *l_e;
long long l_cnt = -1, l_sum = 0;
int	l_items = 0, l_cut = 0;

	printf("-- the loss record with 10 long names: never cut, the counts add up\n");

	CHECK( 0 == pipe(l_pp), "pipe()");
	s_rdstart(&l_r, l_pp[0], 0, 0);
	__util$setlogfd(l_pp[1]);
	CHECK( 1 & __util$logring_init(64 * 1024, 0, 0, 0), "logring_init(64 KiB)");
	for ( l_i = 0; l_i < l_n; l_i++ )
		{
		__util$putmsg_fao($DEFFAC(LRT$K_FACNO) | $DEFMSG(20 + l_i % 10) | $DEFSEV(STS$K_INFO), 1, (fao_prm_t) l_i);
		__util$logdrain(NULL);
		}
	__util$logstat(&l_st);
	__atomic_store_n(&l_r.go, 1, __ATOMIC_RELEASE);
	CHECK( 1 & __util$logflush(5000), "flush");
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[1]);
	s_rdstop(&l_r);
	close(l_pp[0]);

	if ( (l_lp = strstr(l_r.b.p, "%UTILS-W-LOGLOST, ")) )
		{
		l_cnt = strtoll(l_lp + 18, NULL, 10);
		l_e = strchr(l_lp, '\n');
		*l_e = '\0';
		printf("  %s\n", l_lp);
		/* "seq a..b, t1..t2: list" - the list follows the ": " after the second ".." (the times have no ": ") */
		l_q = strstr(strstr(strstr(l_lp, " seq ") + 5, "..") + 2, "..");
		l_q = strstr(l_q, ": ") + 1;
		for ( ; l_q && *l_q; )
			{
			char	*l_comma = strchr(l_q, ','), *l_sp;

			if ( l_comma )
				*l_comma = '\0';
			l_sp = strrchr(l_q, ' ');
			l_sum += strtoll(l_sp + 1, NULL, 10);
			l_items++;
			l_cut += (63 == (int) (l_sp - l_q - 1));	/* " NAME n": the name cut to its field of 63	*/
			l_q = l_comma ? l_comma + 1 : NULL;
			}
		}
	CHECK( l_cnt > 0 && l_cnt == (long long) l_st.lost, "the loss record counts %lld = lost %llu", l_cnt, (unsigned long long) l_st.lost);
	CHECK( l_sum == l_cnt, "the items add up: %lld = %lld (%d items)", l_sum, l_cnt, l_items);
	CHECK( l_items == 9 && l_cut == 8, "8 names cut to 63 octets, and others (%d items, %d cut)", l_items, l_cut);
	free(l_r.b.p);
}


/* ---------------------------------------------------------------- 12. the second review and the owner's decision of 07-DEC-2026 */

/* A datagram socket (syslog, journald): one record per datagram */
static	void	s_dgram (void)
{
int	l_sv [2], l_k = 0, l_bad = 0, l_i;
char	l_b [70000];
ssize_t	l_n;
UTIL$LOGSTAT l_st;

	printf("-- a datagram socket: one record per datagram\n");

	CHECK( 0 == socketpair(AF_UNIX, SOCK_DGRAM, 0, l_sv), "socketpair(SOCK_DGRAM)");
	__util$setlogfd(l_sv[0]);
	CHECK( 1 & __util$logring_init(0, 0, 0, 0), "logring_init()");
	for ( l_i = 0; l_i < 200; l_i++ )
		{
		$LOG_FAO(STS$K_INFO, "datagram record !SL", l_i);
		if ( !(l_i % 20) )
			{
			__util$logdrain(NULL);
			while ( 0 < (l_n = recv(l_sv[1], l_b, sizeof(l_b), MSG_DONTWAIT)) )
				{
				l_k++;
				l_bad += !((l_b[l_n - 1] == '\n') && (memchr(l_b, '\n', (size_t) l_n) == l_b + l_n - 1));
				}
			}
		}
	for ( l_i = 0; l_i < 100; l_i++ )
		{
		__util$logdrain(NULL);
		while ( 0 < (l_n = recv(l_sv[1], l_b, sizeof(l_b), MSG_DONTWAIT)) )
			{
			l_k++;
			l_bad += !((l_b[l_n - 1] == '\n') && (memchr(l_b, '\n', (size_t) l_n) == l_b + l_n - 1));
			}
		}
	__util$logstat(&l_st);
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_sv[0]); close(l_sv[1]);
	CHECK( l_k == 200 && !l_bad, "200 datagrams of one record each (%d, %d not one line)", l_k, l_bad);
	CHECK( l_st.written == 200, "written %llu", (unsigned long long) l_st.written);
}

/* A record which went out in part, then dup2() of a file over the descriptor: the file gets it whole */
static	void	s_partdup (void)
{
int	l_sv [2], l_lfd, l_fd, l_ok, l_sz = 4096, l_i;
char	l_path [64], l_big [1500], l_b [262144];
ssize_t	l_n;
BUF	l_f, l_s = {0};
UTIL$LOGSTAT l_st;

	printf("-- a record in part to a socket, then dup2() of a file: the file gets it whole\n");

	memset(l_big, 'z', sizeof(l_big) - 1);
	l_big[sizeof(l_big) - 1] = '\0';
	CHECK( 0 == socketpair(AF_UNIX, SOCK_STREAM, 0, l_sv), "socketpair()");
	setsockopt(l_sv[0], SOL_SOCKET, SO_SNDBUF, &l_sz, sizeof(l_sz));
	l_lfd = dup(l_sv[0]);
	__util$setlogfd(l_lfd);
	CHECK( 1 & __util$logring_init(0, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init()");
	for ( l_i = 0; l_i < 40; l_i++ )
		$LOG_FAO(STS$K_INFO, "big !SL !AZ", l_i, l_big);
	__util$logdrain(NULL);
	__util$logstat(&l_st);
	CHECK( l_st.partial > 0, "a partial send happened (%llu)", (unsigned long long) l_st.partial);
	while ( 0 < (l_n = recv(l_sv[1], l_b, sizeof(l_b), MSG_DONTWAIT)) )
		s_bufadd(&l_s, l_b, (size_t) l_n);

	l_fd = s_tmpfile(l_path);
	dup2(l_fd, l_lfd);
	CHECK( 1 & __util$logflush(2000), "flush to the file");
	__util$logstat(&l_st);
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_lfd); close(l_sv[0]); close(l_sv[1]);

	s_readfile(l_path, &l_f);
	CHECK( l_f.len > 30 && l_f.p[2] == '-' && l_f.p[5] == '-', "the file starts with a whole record ('%.24s')", l_f.p);
	{
	long long l_nf = s_seqcheck(&l_f, -1, &l_ok);
	long long l_ns = s_count(l_s.p ? l_s.p : "", "\n");

	CHECK( l_ok && (l_ns + l_nf == 40), "socket %lld whole + file %lld = 40", l_ns, l_nf);
	}
	CHECK( l_st.written == 40 && l_st.accepted == l_st.written + l_st.ringfail + l_st.pending, "each record counted once (written %llu)",
		(unsigned long long) l_st.written);
	close(l_fd); unlink(l_path); free(l_f.p); free(l_s.p);
}

/* ERROR is synchronous: when the call returns, everything before it and the ERROR itself are in the log */
static	void	s_errsync (void)
{
char	l_path [64];
int	l_fd = s_tmpfile(l_path), l_i, l_ok;
BUF	l_b;

	printf("-- ERROR and FATAL are synchronous: all before them is out when they are\n");

	__util$setlogfd(l_fd);
	CHECK( 1 & __util$logring_init(0, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init()");
	for ( l_i = 0; l_i < 100; l_i++ )
		$LOG_FAO(STS$K_INFO, "info before the error !SL", l_i);
	$PUTMSG_FAO(LRT$_ERR, 42);
	s_readfile(l_path, &l_b);				/* No drain, no flush	*/
	CHECK( 100 == s_count(l_b.p, "info before the error") && strstr(l_b.p, "%TFAC-E-ERR, error 42"), "100 records and the ERROR are in the file");
	CHECK( 101 == s_seqcheck(&l_b, -1, &l_ok) && l_ok, "in order, the ERROR last");
	free(l_b.p);
	$LOG_FAO(STS$K_INFO, "info after the error");
	s_readfile(l_path, &l_b);
	CHECK( !strstr(l_b.p, "info after the error"), "an INFO after it stays in the ring");
	free(l_b.p);
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_fd); unlink(l_path);
}

/* STARLET_LOGRING=OFF: the ring stays off */
static	void	s_envoff (void)
{
	printf("-- STARLET_LOGRING=OFF keeps the log synchronous\n");

	setenv("STARLET_LOGRING", "OFF", 1);
	CHECK( UTIL$_LOGOFF == __util$logring_init(0, 0, 0, 0), "logring_init() -> LOGOFF");
	CHECK( UTIL$S_INVARG == __util$logring_init(1024, 0, 0, 0), "bad arguments -> INVARG, also with STARLET_LOGRING=OFF");
	CHECK( 1 & UTIL$_LOGOFF, "LOGOFF is a success");
	{
	UTIL$LOGSTAT l_st;

	__util$logstat(&l_st);
	CHECK( !l_st.active, "the ring is off");
	}
	unsetenv("STARLET_LOGRING");
}

/* The crash dump: a child crashes with records in the ring; the log has them and LOGCRASH, the exit status is the signal */
static	volatile int	s_crstop;

static	void *	s_crlogger (void *a_arg)
{
long	l_i = 0;

	(void) a_arg;
	while ( !__atomic_load_n(&s_crstop, __ATOMIC_ACQUIRE) )
		$LOG_FAO(STS$K_INFO, "thread !SL record !SL", (long) (intptr_t) a_arg, l_i++);
	return	NULL;
}

static	int	s_recurse (int a_n);
static	int	(* volatile s_recursep) (int) = s_recurse;	/* Through a pointer: the compiler does not see the recursion	*/

static	int	s_recurse (int a_n)
{
volatile char	l_pad [4096];

	l_pad[0] = (char) a_n;
	return	s_recursep(a_n + 1) + l_pad[0];
}

static	void	s_crash1 (int a_how)
{
static const char *l_what [] = { "SIGSEGV", "abort()", "abort() while other threads log", "a stack overflow" };
static const int l_sig [] = { SIGSEGV, SIGABRT, SIGABRT, SIGSEGV };
char	l_path [64];
int	l_fd = s_tmpfile(l_path), l_st = 0, l_ok;
pid_t	l_pid;
BUF	l_b;
char	*l_lc;
int64_t	l_t0 = s_nowms();

	printf("-- the crash dump: %s\n", l_what[a_how]);

	if ( 0 == (l_pid = fork()) )
		{
		struct rlimit l_rl = { 0, 0 };

		setrlimit(RLIMIT_CORE, &l_rl);			/* No core file of the test	*/
		__util$setlogfd(l_fd);
		__util$logring_init(0, UTIL$M_LOGRING_SEQ, 0, 0);
		for ( int i = 0; i < 1000; i++ )
			$LOG_FAO(STS$K_INFO, "before the crash !SL", i);

		if ( a_how == 2 )
			{
			pthread_t l_th [3];

			for ( int k = 0; k < 3; k++ )
				pthread_create(&l_th[k], NULL, s_crlogger, (void *) (intptr_t) k);
			usleep(50000);
			abort();
			}
		if ( a_how == 1 )
			abort();
		if ( a_how == 3 )
			return (void) _exit(s_recurse(0));
		*s_badp = 1;			/* Not NULL: UBSan would stop at a store to NULL before the fault */
		_exit(0);
		}

	waitpid(l_pid, &l_st, 0);
	CHECK( s_diedof(l_st, l_sig[a_how]), "the child died of signal %d (status %#x)", l_sig[a_how], l_st);
	CHECK( s_nowms() - l_t0 < 5000, "within the limits (%lld ms)", (long long) (s_nowms() - l_t0));

	s_readfile(l_path, &l_b);
	l_lc = strstr(l_b.p, "%UTILS-F-LOGCRASH, signal ");
	if ( l_lc )
		printf("  %.*s\n", (int) (strchr(l_lc, '\n') - l_lc), l_lc);
	CHECK( l_lc && (atoi(l_lc + 26) == l_sig[a_how]), "LOGCRASH with the signal");
	CHECK( 1000 == s_count(l_b.p, "before the crash "), "all 1000 records before the crash (%u)", s_count(l_b.p, "before the crash "));
	if ( a_how != 2 )
		CHECK( 1001 == s_seqcheck(&l_b, -1, &l_ok) && l_ok, "in order, no gaps, LOGCRASH numbered after them");
	else	{
		/* The threads: whole lines only; the numbers in order (a thread's record counted in LOGCRASH as not complete is not there) */
		char	*l_p, *l_e;
		int	l_whole = 1;

		for ( l_p = l_b.p; (l_e = strchr(l_p, '\n')); l_p = l_e + 1 )
			if ( (l_p[2] != '-') && strncmp(l_p, "%UTILS", 6) )
				l_whole = 0;
		CHECK( l_whole, "only whole lines");
		}
	if ( a_how != 2 )
		CHECK( l_lc && (s_count(l_lc, "\n") == 1), "LOGCRASH is the last line");
	else	CHECK( l_lc && (s_count(l_lc, "\n") == 1 + s_count(l_lc, " thread ")),
			"after LOGCRASH only the other threads' records, written synchronously while the process ends");
	close(l_fd); unlink(l_path); free(l_b.p);
}

static	void	s_crash (void)
{
	/* A sanitizer has its own handler of SIGSEGV: for the ring it is a handler of the program, no dump - faults without one	*/
	if ( !LRT$K_SANITIZED )
		{
		s_crash1(0);
		s_crash1(3);
		}
	s_crash1(1);
	s_crash1(2);
}

/* ---------------------------------------------------------------- */

/* ---------------------------------------------------------------- 13. the third review: the crash handler */

/* Run <a_fn> in a child which logs into <a_path> through a ring; returns the wait status, <a_ms> - how long it took */
static	int	s_child (void (*a_fn) (int), int a_arg, int a_fd, int64_t *a_ms)
{
pid_t	l_pid;
int	l_st = 0;
int64_t	l_t0 = s_nowms();

	if ( 0 == (l_pid = fork()) )
		{
		struct rlimit l_rl = { 0, 0 };

		setrlimit(RLIMIT_CORE, &l_rl);
		__util$setlogfd(a_fd);
		a_fn(a_arg);
		_exit(0);
		}
	waitpid(l_pid, &l_st, 0);
	*a_ms = s_nowms() - l_t0;
	return	l_st;
}

/* A pipe whose reader took a little and stopped: the dump must not hang there */
static	void	s_c_blk (int a_arg)
{
static char l_big [3001];

	(void) a_arg;
	memset(l_big, 'A', 3000);
	__util$logring_init(1 << 20, 0, 300, 300);
	for ( int i = 0; i < 200; i++ )
		$LOG_FAO(STS$K_INFO, "record !SL !AZ", i, l_big);
	__util$logdrain(NULL);
	usleep(200000);
	abort();
}

/* The reader is gone: the dump gets EPIPE, the status stays the signal's */
static	void	s_c_epipe (int a_how)
{
	__util$logring_init(1 << 16, 0, 300, 300);
	$LOG_FAO(STS$K_INFO, "record");
	usleep(100000);					/* The parent closes the read end	*/
	if ( a_how )
		abort();
	*s_badp = 1;			/* Not NULL: UBSan would stop at a store to NULL before the fault */
}

/* A program handler: __util$logcrash(), then a line of its own (synchronous: the ring is closed), then _exit() */
static	void	s_c_phand (int a_sig)
{
	__util$logcrash(a_sig);
	$LOG_FAO(STS$K_FATAL, "the program's handler: signal !SL", a_sig);
	_exit(3);
}

static	void	s_c_prog (int a_arg)
{
	(void) a_arg;
	signal(SIGABRT, s_c_phand);
	__util$logring_init(1 << 16, 0, 300, 300);
	$LOG_FAO(STS$K_INFO, "before");
	abort();
}

/* Several threads fault at once: one dump, whole */
static	void *	s_c_fault (void *a_arg)
{
	(void) a_arg;
	usleep(1000);
	*s_badp = 1;			/* Not NULL: UBSan would stop at a store to NULL before the fault */
	return	NULL;
}

static	void	s_c_multi (int a_arg)
{
pthread_t	l_t [4];

	(void) a_arg;
	__util$logring_init(1 << 16, UTIL$M_LOGRING_SEQ, 0, 0);
	for ( int i = 0; i < 100; i++ )
		$LOG_FAO(STS$K_INFO, "before !SL", i);
	for ( int k = 0; k < 4; k++ )
		pthread_create(&l_t[k], NULL, s_c_fault, NULL);
	pause();
}

/* A stack overflow in a thread which asked for an alternate stack */
static	void *	s_c_ovf (void *a_arg)
{
	(void) a_arg;
	__util$logring_thread();
	$LOG_FAO(STS$K_INFO, "the thread overflows");
	return	(void *) (intptr_t) s_recursep(0);
}

static	void	s_c_thrdovf (int a_arg)
{
pthread_t	l_t;

	(void) a_arg;
	__util$logring_init(1 << 16, 0, 0, 0);
	$LOG_FAO(STS$K_INFO, "before");
	pthread_create(&l_t, NULL, s_c_ovf, NULL);
	pthread_join(l_t, NULL);
}

static	void	s_crash3 (void)
{
char	l_path [64];
int	l_fd, l_st, l_pp [2];
int64_t	l_ms;
BUF	l_b;
char	l_sig [64];

	printf("-- the crash handler: a blocking pipe which stops, EPIPE, a program handler, faults at once, an overflow in a thread\n");

	/* A blocking pipe whose reader stopped: dead within the limits, as SIGABRT */
	CHECK( 0 == pipe(l_pp), "pipe()");
	{
	pid_t	l_pid;
	char	l_buf [8192];

	l_ms = s_nowms();
	if ( 0 == (l_pid = fork()) )
		{
		struct rlimit l_rl = { 0, 0 };

		setrlimit(RLIMIT_CORE, &l_rl);
		close(l_pp[0]);
		__util$setlogfd(l_pp[1]);
		s_c_blk(0);
		}
	close(l_pp[1]);
	usleep(100000);
	CHECK( 0 < read(l_pp[0], l_buf, sizeof(l_buf)), "the reader took a little");
	waitpid(l_pid, &l_st, 0);
	l_ms = s_nowms() - l_ms;
	close(l_pp[0]);
	CHECK( WIFSIGNALED(l_st) && (SIGABRT == WTERMSIG(l_st)) && (l_ms < 2000), "a stuck pipe: dead of SIGABRT in %lld ms (limit 300 + 200 ms)",
		(long long) l_ms);
	}

	/* EPIPE in the dump: the status is the signal's, not SIGPIPE */
	for ( int l_how = LRT$K_SANITIZED; l_how < 2; l_how++ )
		{
		pid_t	l_pid;

		CHECK( 0 == pipe(l_pp), "pipe()");
		if ( 0 == (l_pid = fork()) )
			{
			struct rlimit l_rl = { 0, 0 };

			setrlimit(RLIMIT_CORE, &l_rl);
			close(l_pp[0]);
			__util$setlogfd(l_pp[1]);
			s_c_epipe(l_how);
			}
		close(l_pp[0]); close(l_pp[1]);
		waitpid(l_pid, &l_st, 0);
		CHECK( s_diedof(l_st, l_how ? SIGABRT : SIGSEGV) && !(WIFSIGNALED(l_st) && (SIGPIPE == WTERMSIG(l_st))), "no reader: dead of signal %d, not SIGPIPE (%d)",
			l_how ? SIGABRT : SIGSEGV, WIFSIGNALED(l_st) ? WTERMSIG(l_st) : -1);
		}

	/* The program's handler logs: its line is there, after LOGCRASH; its exit status */
	l_fd = s_tmpfile(l_path);
	l_st = s_child(s_c_prog, 0, l_fd, &l_ms);
	s_readfile(l_path, &l_b);
	CHECK( WIFEXITED(l_st) && (3 == WEXITSTATUS(l_st)), "the program's handler ended it (status %#x)", l_st);
	CHECK( strstr(l_b.p, "%UTILS-F-LOGCRASH") && strstr(l_b.p, "the program's handler: signal 6")
		&& (strstr(l_b.p, "%UTILS-F-LOGCRASH") < strstr(l_b.p, "the program's handler")), "the handler's record is written, after LOGCRASH:\n%s", l_b.p);
	close(l_fd); unlink(l_path); free(l_b.p);

	if ( !LRT$K_SANITIZED )
		{
		/* Four threads fault at once: one LOGCRASH, the records before it */
		l_fd = s_tmpfile(l_path);
		l_st = s_child(s_c_multi, 0, l_fd, &l_ms);
		s_readfile(l_path, &l_b);
		CHECK( s_diedof(l_st, SIGSEGV), "faults at once: SIGSEGV (%#x)", l_st);
		CHECK( 1 == s_count(l_b.p, "%UTILS-F-LOGCRASH") && 100 == s_count(l_b.p, "before "), "one LOGCRASH, 100 records before it");
		close(l_fd); unlink(l_path); free(l_b.p);

		/* A stack overflow in a thread with __util$logring_thread() */
		l_fd = s_tmpfile(l_path);
		l_st = s_child(s_c_thrdovf, 0, l_fd, &l_ms);
		s_readfile(l_path, &l_b);
		CHECK( s_diedof(l_st, LRT$K_THROVF), "an overflow in a thread: SIGSEGV or (macOS) SIGBUS (%#x)", l_st);
		snprintf(l_sig, sizeof(l_sig), "%%UTILS-F-LOGCRASH, signal %d", LRT$K_THROVF);
		CHECK( strstr(l_b.p, "the thread overflows") && strstr(l_b.p, l_sig), "dumped from the thread's alternate stack");
		close(l_fd); unlink(l_path); free(l_b.p);
		}
}

/* A recovering handler of the program (siglongjmp): the ring goes on after the dump */
static	sigjmp_buf	s_jb;

static	void	s_fpe (int a_sig)
{
	(void) a_sig;
	siglongjmp(s_jb, 1);
}

static	void	s_recover (void)
{
char	l_path [64];
int	l_fd = s_tmpfile(l_path), l_ok;
BUF	l_b;
UTIL$LOGSTAT l_st;
struct sigaction l_cur;

	/*
	 * ThreadSanitizer does not follow a siglongjmp() out of a handler called through the crash handler: it still sees
	 * the program "inside the signal" afterwards and takes the plain __util$logring_end() of main() for a signal-unsafe
	 * call (free()). The case runs in every other build.
	 */
	if ( LRT$K_TSAN )
		{
		printf("-- a handler of the program which deals with the signal (siglongjmp): skipped under ThreadSanitizer\n");
		close(l_fd); unlink(l_path);
		}
	else	{
		printf("-- a handler of the program which deals with the signal: no dump; SIGABRT sent by kill() and handled: the dump, then the ring goes on\n");

		signal(SIGFPE, s_fpe);
		__util$setlogfd(l_fd);
		CHECK( 1 & __util$logring_init(1 << 16, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init()");
		for ( int i = 0; i < 5; i++ )
			$LOG_FAO(STS$K_INFO, "before !SL", i);
		if ( !sigsetjmp(s_jb, 1) )
			raise(SIGFPE);
		for ( int i = 0; i < 3; i++ )
			$LOG_FAO(STS$K_INFO, "after recovery !SL", i);
		$PUTMSG_FAO(LRT$_ERR, 7);
		CHECK( 1 & __util$logflush(1000), "flush");
		__util$logstat(&l_st);
		CHECK( l_st.accepted == l_st.written && !l_st.pending, "accepted %llu = written %llu", (unsigned long long) l_st.accepted,
			(unsigned long long) l_st.written);
		sigaction(SIGFPE, NULL, &l_cur);
		CHECK( (l_cur.sa_flags & SA_SIGINFO) && l_cur.sa_sigaction, "the crash handler is in place again");
		__util$logring_end(0);
		signal(SIGFPE, SIG_DFL);
		__util$setlogfd(STDOUT_FILENO);

		s_readfile(l_path, &l_b);
		CHECK( !strstr(l_b.p, "LOGCRASH") && 3 == s_count(l_b.p, "after recovery") && strstr(l_b.p, "%TFAC-E-ERR, error 7"),
			"a handler of the program (siglongjmp): no dump, the records go on");
		CHECK( 9 == s_seqcheck(&l_b, -1, &l_ok) && l_ok, "numbered in order, no duplicate:\n%s", l_b.p);
		close(l_fd); unlink(l_path); free(l_b.p);
		}

	/* An ignored SIGSEGV sent by kill(): it stays ignored */
		{
		pid_t	l_pid;
		int	l_ws;

		if ( 0 == (l_pid = fork()) )
			{
			signal(SIGSEGV, SIG_IGN);
			__util$setlogfd(open("/dev/null", O_WRONLY));
			__util$logring_init(1 << 16, 0, 0, 0);
			kill(getpid(), SIGSEGV);
			usleep(50000);
			_exit(7);
			}
		waitpid(l_pid, &l_ws, 0);
		CHECK( WIFEXITED(l_ws) && (7 == WEXITSTATUS(l_ws)), "an ignored SIGSEGV from kill() stays ignored (%#x)", l_ws);
		}

	/* A handler set after init stays after __util$logring_end() */
	{
	struct sigaction l_sa;

	__util$setlogfd(open("/dev/null", O_WRONLY));
	__util$logring_init(1 << 16, 0, 0, 0);
	signal(SIGBUS, s_fpe);
	__util$logring_end(0);
	sigaction(SIGBUS, NULL, &l_sa);
	CHECK( l_sa.sa_handler == s_fpe, "the program's later handler stays");
	signal(SIGBUS, SIG_DFL);
	}
}


/* SIGABRT sent by kill() to a program which handles it (it returns): no dump, the ring goes on, counts exact */
static	volatile int	s_abrtn;

static	void	s_abrth (int a_sig)
{
	(void) a_sig;
	s_abrtn++;
}

static	void	s_abrtgo (void)
{
char	l_path [64];
int	l_fd = s_tmpfile(l_path), l_ok;
BUF	l_b;
UTIL$LOGSTAT l_st;

	printf("-- SIGABRT by kill(), handled by the program: no dump, the ring goes on with exact counts\n");

	signal(SIGABRT, s_abrth);
	__util$setlogfd(l_fd);
	CHECK( 1 & __util$logring_init(1 << 16, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init()");
	for ( int i = 0; i < 5; i++ )
		$LOG_FAO(STS$K_INFO, "before !SL", i);
	kill(getpid(), SIGABRT);
	CHECK( 1 == s_abrtn, "the program's handler ran");
	for ( int i = 0; i < 3; i++ )
		$LOG_FAO(STS$K_INFO, "after !SL", i);
	CHECK( 1 & __util$logflush(1000), "flush");
	__util$logstat(&l_st);
	CHECK( l_st.accepted == l_st.written + l_st.ringfail + l_st.pending && !l_st.closed, "accepted %llu = written %llu + ringfail %llu + pending %llu",
		(unsigned long long) l_st.accepted, (unsigned long long) l_st.written, (unsigned long long) l_st.ringfail, (unsigned long long) l_st.pending);
	__util$logring_end(0);
	signal(SIGABRT, SIG_DFL);
	__util$setlogfd(STDOUT_FILENO);

	s_readfile(l_path, &l_b);
	CHECK( !strstr(l_b.p, "LOGCRASH") && 5 == s_count(l_b.p, "before ") && 3 == s_count(l_b.p, "after "), "no dump, every record once");
	CHECK( 8 == s_seqcheck(&l_b, -1, &l_ok) && l_ok, "numbered in order");
	close(l_fd); unlink(l_path); free(l_b.p);
}

/* The default action of each fatal signal: the dump and LOGCRASH, and the same exit status as without the ring */
static	void	s_c_raise (int a_how)
{
	__util$logring_init(1 << 16, 0, 300, 300);
	$LOG_FAO(STS$K_INFO, "before the signal");
	switch ( a_how )
		{
		case 0:	raise(SIGSEGV);	break;
		case 1:	raise(SIGBUS);	break;
		case 2:	raise(SIGILL);	break;
		case 3:	raise(SIGFPE);	break;
		case 4:	raise(SIGABRT);	break;
		case 5:	*s_badp = 1;	break;			/* Real faults	*/
		case 6:	{ volatile int l_z = 0; l_z = 10 / l_z; (void) l_z; break; }
		case 7:	__builtin_trap();
		case 8:	raise(SIGTRAP);	break;
#if	LRT$K_X86
		case 9:	__asm__ volatile ("int3");	break;	/* A trap: the instruction is passed, a return would go on	*/
#endif
		}
}

static	void	s_dflmatrix (void)
{
static const int l_sig [] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGSEGV, SIGFPE, LRT$K_TRAPSIG, SIGTRAP, SIGTRAP };
char	l_path [64];
int	l_fd, l_st1, l_st2, l_how;
int64_t	l_ms;
BUF	l_b;

	printf("-- the default action: dump and LOGCRASH, the exit status as without the ring\n");

	for ( l_how = 0; l_how < 10; l_how++ )
		{
		if ( LRT$K_SANITIZED && (4 != l_how) )
			continue;				/* A sanitizer handles these itself	*/
		if ( ((6 == l_how) || (9 == l_how)) && !LRT$K_X86 )
			continue;				/* No trap on a division by zero, no int3 here	*/

		l_fd = s_tmpfile(l_path);
		setenv("STARLET_LOGRING", "OFF", 1);
		l_st1 = s_child(s_c_raise, l_how, l_fd, &l_ms);
		unsetenv("STARLET_LOGRING");
		CHECK( 0 == ftruncate(l_fd, 0) && 0 == lseek(l_fd, 0, SEEK_SET), "ftruncate()");
		l_st2 = s_child(s_c_raise, l_how, l_fd, &l_ms);
		s_readfile(l_path, &l_b);
		CHECK( (l_st1 == l_st2) && s_diedof(l_st2, l_sig[l_how]), "case %d: the same status with and without the ring (%#x, %#x)", l_how, l_st1, l_st2);
		CHECK( strstr(l_b.p, "before the signal") && strstr(l_b.p, "%UTILS-F-LOGCRASH"), "case %d: the dump and LOGCRASH", l_how);
		close(l_fd); unlink(l_path); free(l_b.p);
		}
}

/* __util$logring_end() while another thread dumps into a full pipe: it waits, never frees under the dump */
static	void *	s_c_aborter (void *a_arg)
{
	(void) a_arg;
	usleep(50000);
	abort();
	return	NULL;
}

static	void	s_c_endrace (int a_arg)
{
static char	l_big [1500];
pthread_t	l_t;

	(void) a_arg;
	memset(l_big, 'x', sizeof(l_big) - 1);
	__util$logring_init(1 << 20, 0, 1000, 300);
	for ( int i = 0; i < 2000; i++ )
		$LOG_FAO(STS$K_INFO, "!AZ", l_big);
	pthread_create(&l_t, NULL, s_c_aborter, NULL);
	usleep(200000);					/* The dump writes into the full pipe now	*/
	__util$logring_end(100);
	pause();
}

static	void	s_endrace (void)
{
int	l_pp [2], l_st;
pid_t	l_pid;

	printf("-- logring_end() while another thread dumps: no use after free\n");

	CHECK( 0 == pipe(l_pp), "pipe()");
	if ( 0 == (l_pid = fork()) )
		{
		struct rlimit l_rl = { 0, 0 };

		setrlimit(RLIMIT_CORE, &l_rl);
		close(l_pp[0]);
		__util$setlogfd(l_pp[1]);
		s_c_endrace(0);
		_exit(0);
		}
	close(l_pp[1]);
	waitpid(l_pid, &l_st, 0);
	close(l_pp[0]);
	CHECK( s_diedof(l_st, SIGABRT), "the child died of SIGABRT, not of a fault (%#x)", l_st);
}

/* ERROR records under writers which keep logging: the wait is bounded by the snapshot, the drain too */
static	volatile int	s_spstop;

static	void *	s_spam (void *a_arg)
{
	(void) a_arg;
	while ( !__atomic_load_n(&s_spstop, __ATOMIC_ACQUIRE) )
		$LOG_FAO(STS$K_INFO, "info spam");
	return	NULL;
}

static	void	s_errspam (void)
{
pthread_t	l_t [6];
int64_t		l_t0, l_max = 0, l_dmax = 0;
UTIL$LOGSTAT	l_st;
int		l_n = s_quick ? 2 : 6;

	printf("-- ERROR and the drain while %d threads keep logging: bounded\n", l_n);

	__util$setlogfd(open("/dev/null", O_WRONLY));
	CHECK( 1 & __util$logring_init(1 << 20, 0, 0, 300), "logring_init(wait 300 ms)");
	__atomic_store_n(&s_spstop, 0, __ATOMIC_RELEASE);
	for ( int k = 0; k < l_n; k++ )
		pthread_create(&l_t[k], NULL, s_spam, NULL);
	usleep(50000);
	for ( int i = 0; i < 20; i++ )
		{
		l_t0 = s_nowus();
		$PUTMSG_FAO(LRT$_ERR, i);
		l_max = $MAX(l_max, s_nowus() - l_t0);
		l_t0 = s_nowus();
		__util$logdrain(NULL);
		l_dmax = $MAX(l_dmax, s_nowus() - l_t0);
		}
	__atomic_store_n(&s_spstop, 1, __ATOMIC_RELEASE);
	for ( int k = 0; k < l_n; k++ )
		pthread_join(l_t[k], NULL);
	__util$logstat(&l_st);
	CHECK( l_max < 300000 && !l_st.waitfails, "the longest ERROR %lld us, no wait ran out (%llu)", (long long) l_max, (unsigned long long) l_st.waitfails);
	CHECK( l_dmax < 300000, "the longest drain %lld us", (long long) l_dmax);
	printf("  the longest ERROR %lld us, the longest drain %lld us\n", (long long) l_max, (long long) l_dmax);
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
}

/* ---------------------------------------------------------------- 14. the sixth review */

/* The crash dump walks over a short PAD (16 octets) at the end of the ring */
static	void	s_c_pad (int a_arg)
{
char	l_line [100];

	(void) a_arg;
	memset(l_line, 'x', 87);
	l_line[87] = '\0';
	__util$logring_init(65536, 0, 0, 0);		/* 88 octets + header = 120: 65536 % 120 = 16 - a PAD of 16 at the end	*/
	for ( int i = 0; i < 546; i++ )
		{
		__util$out("%s", l_line);
		__util$logdrain(NULL);
		}
	for ( int i = 0; i < 10; i++ )
		__util$out("%s", l_line);
	abort();
}

/* Exit handlers registered before the ring and destructors log after the exit flush: written synchronously */
static	void	s_c_exith (void)
{
	$LOG_FAO(STS$K_INFO, "from an exit handler");
}

static	void	s_c_ax (int a_arg)
{
	(void) a_arg;
	atexit(s_c_exith);
	__util$logring_init(0, 0, 0, 0);
	$LOG_FAO(STS$K_INFO, "in the program");
	exit(0);
}

static	void	s_review6 (void)
{
char	l_path [64];
int	l_fd, l_st, l_pp [2], l_sv [2], l_sz;
int64_t	l_ms;
BUF	l_b;
UTIL$LOGSTAT l_s;

	printf("-- the sixth review: a short PAD in the dump, exit handlers, FATAL with one limit, O_NONBLOCK, a datagram refused\n");

	l_fd = s_tmpfile(l_path);
	l_st = s_child(s_c_pad, 0, l_fd, &l_ms);
	s_readfile(l_path, &l_b);
	CHECK( s_diedof(l_st, SIGABRT) && 556 == s_count(l_b.p, "xxxxxxxxxx\n") && strstr(l_b.p, "10 record(s)") && strstr(l_b.p, " 0 not complete"),
		"the dump goes over the short PAD: all 10 records");
	close(l_fd); unlink(l_path); free(l_b.p);

	l_fd = s_tmpfile(l_path);
	l_st = s_child(s_c_ax, 0, l_fd, &l_ms);
	s_readfile(l_path, &l_b);
	CHECK( WIFEXITED(l_st) && strstr(l_b.p, "in the program") && strstr(l_b.p, "from an exit handler"), "the record of a later exit handler is written");
	close(l_fd); unlink(l_path); free(l_b.p);

	/* FATAL with a reader which does not read: one limit (exitms), not two	*/
	CHECK( 0 == pipe(l_pp), "pipe()");
	__util$setlogfd(l_pp[1]);
	CHECK( 1 & __util$logring_init(0, 0, 500, 300), "logring_init(exit 500 ms)");
	for ( int i = 0; i < 3000; i++ )
		{
		$LOG_FAO(STS$K_INFO, "fill !SL", i);
		__util$logdrain(NULL);
		}
	l_ms = s_nowms();
	$LOG_FAO(STS$K_FATAL, "fatal");
	l_ms = s_nowms() - l_ms;
	CHECK( l_ms >= 450 && l_ms < 700, "FATAL waited one exit limit: %lld ms", (long long) l_ms);
	__util$logring_end(10);
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[0]); close(l_pp[1]);

	/* O_NONBLOCK set on the descriptor in the middle of a record: the same stream, no record twice	*/
	{
	READER	l_r;
	char	l_big [1500];
	int	l_ok;

	CHECK( 0 == socketpair(AF_UNIX, SOCK_STREAM, 0, l_sv), "socketpair()");
	l_sz = 4096;
	setsockopt(l_sv[0], SOL_SOCKET, SO_SNDBUF, &l_sz, sizeof(l_sz));
	memset(l_big, 'n', sizeof(l_big) - 1);
	l_big[sizeof(l_big) - 1] = '\0';
	__util$setlogfd(l_sv[0]);
	CHECK( 1 & __util$logring_init(0, UTIL$M_LOGRING_SEQ, 0, 0), "logring_init()");
	for ( int i = 0; i < 40; i++ )
		$LOG_FAO(STS$K_INFO, "nb !SL !AZ", i, l_big);
	__util$logdrain(NULL);				/* A part of a record goes out	*/
	fcntl(l_sv[0], F_SETFL, fcntl(l_sv[0], F_GETFL) | O_NONBLOCK);
	s_rdstart(&l_r, l_sv[1], 1, 0);
	CHECK( 1 & __util$logflush(3000), "flush");
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	shutdown(l_sv[0], SHUT_WR);
	s_rdstop(&l_r);
	close(l_sv[0]); close(l_sv[1]);
	{
	long long l_nn = s_seqcheck(&l_r.b, -1, &l_ok);

	CHECK( 40 == s_count(l_r.b.p, "%LRT-I:  nb ") + s_count(l_r.b.p, "%LRT-I: nb ") && l_ok && l_nn >= 40,
		"40 records once each, in order (no duplicate after O_NONBLOCK): %lld lines", l_nn);
	}
	free(l_r.b.p);
	}

	/* A datagram socket refuses one record (too big): only that one is lost and counted	*/
	{
	char	l_big [1900], l_d [4096];
	int	l_k = 0, l_wr = 0;
	ssize_t	l_n;

	CHECK( 0 == socketpair(AF_UNIX, SOCK_DGRAM, 0, l_sv), "socketpair(SOCK_DGRAM)");
	l_sz = 1024;
	setsockopt(l_sv[0], SOL_SOCKET, SO_SNDBUF, &l_sz, sizeof(l_sz));
	memset(l_big, 'g', sizeof(l_big) - 1);
	l_big[sizeof(l_big) - 1] = '\0';
	__util$setlogfd(l_sv[0]);
	CHECK( 1 & __util$logring_init(0, 0, 0, 0), "logring_init()");
	$LOG_FAO(STS$K_INFO, "small 1");
	$LOG_FAO(STS$K_INFO, "big !AZ", l_big);
	$LOG_FAO(STS$K_INFO, "small 2");
	for ( int i = 0; i < 20; i++ )
		{
		__util$logdrain(NULL);
		while ( 0 < (l_n = recv(l_sv[1], l_d, sizeof(l_d), MSG_DONTWAIT)) )
			{
			l_k++;
			l_wr += (NULL != memmem(l_d, (size_t) l_n, "-W-LOGWRERR,", 12));
			}
		}
	__util$logstat(&l_s);
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);
	close(l_sv[0]); close(l_sv[1]);
	if ( l_s.ringfail )
		CHECK( 3 == l_k && 1 == l_wr && 1 == l_s.ringfail && 3 == l_s.written,
			"the two small ones and the LOGWRERR summary arrived, the big one counted (%d, %d LOGWRERR, fail %llu, written %llu)",
			l_k, l_wr, (unsigned long long) l_s.ringfail, (unsigned long long) l_s.written);
	else	printf("  (the system took a datagram of %zu octets: nothing to refuse)\n", sizeof(l_big));
	}
}

/* ---------------------------------------------------------------- 15. the seventh review: the exit handler */

/* The reader is late: the exit flush runs out of time - what is left is counted, a record of a destructor (run after the
** exit handlers) and LOGWRERR follow
*/
static	volatile int	s_latedtor;

static	void	s_c_late (void) __attribute__((destructor));
static	void	s_c_late (void)
{
	if ( s_latedtor )
		$LOG_FAO(STS$K_WARN, "late atexit record");
}

static	void	s_c_axlate (int a_arg)
{
	(void) a_arg;
	s_latedtor = 1;
	__util$logring_init(1 << 20, 0, 200, 100);
	for ( int i = 0; i < 3000; i++ )
		$LOG_FAO(STS$K_INFO, "rec !SL", i);
	exit(0);
}

static	void *	s_latereader2 (void *a_arg)
{
READER	*l_r = a_arg;

	usleep(1000000);
	__atomic_store_n(&l_r->go, 1, __ATOMIC_RELEASE);
	return	NULL;
}

static	void	s_review7 (void)
{
int	l_pp [2], l_st;
pid_t	l_pid;
READER	l_r;
pthread_t l_t;
char	*l_ww;
long long l_cnt = -1;

	printf("-- the exit flush runs out of time; flush with failed writes; the read end of a pipe as the log\n");

	/* The reader threads start after the fork(): the child calls exit(), and under AddressSanitizer a child of a process
	** with threads may hang in the leak check at exit (an allocator lock held by a thread which is not in the child)
	*/
	CHECK( 0 == pipe(l_pp), "pipe()");
	if ( 0 == (l_pid = fork()) )
		{
		close(l_pp[0]);
		__util$setlogfd(l_pp[1]);
		s_c_axlate(0);
		}
	s_rdstart(&l_r, l_pp[0], 0, 0);
	pthread_create(&l_t, NULL, s_latereader2, &l_r);
	close(l_pp[1]);
	waitpid(l_pid, &l_st, 0);
	pthread_join(l_t, NULL);
	s_rdstop(&l_r);
	close(l_pp[0]);
	if ( (l_ww = strstr(l_r.b.p, "%UTILS-W-LOGWRERR, ")) )
		l_cnt = strtoll(l_ww + 19, NULL, 10);
	CHECK( l_ww && strstr(l_r.b.p, "late atexit record") && (strstr(l_r.b.p, "late atexit record") < l_ww),
		"the late record, then the summary of what the exit flush left");
	CHECK( (long long) s_count(l_r.b.p, "%LRT-I:  rec ") + (long long) s_count(l_r.b.p, "%LRT-I: rec ") + l_cnt == 3000,
		"written + left (counted) = 3000 (left %lld)", l_cnt);
	free(l_r.b.p);

	/* __util$logflush() when a part goes to ringfail: not SUCCESS but LOGWRERR (the reader is gone: EPIPE)	*/
	{
	UTIL$LOGSTAT	l_s;
	unsigned	l_rc;

	signal(SIGPIPE, SIG_IGN);
	CHECK( 0 == pipe(l_pp), "pipe()");
	close(l_pp[0]);
	__util$setlogfd(l_pp[1]);
	CHECK( 1 & __util$logring_init(0, 0, 0, 0), "logring_init()");
	for ( int i = 0; i < 5; i++ )
		$LOG_FAO(STS$K_INFO, "into a broken pipe !SL", i);
	l_rc = __util$logflush(500);
	__util$logstat(&l_s);
	CHECK( (UTIL$_LOGWRERR == l_rc) && (5 <= l_s.ringfail), "flush: LOGWRERR, 5 counted as not written (%#x, %llu)", l_rc,
		(unsigned long long) l_s.ringfail);
	__util$logring_end(10);
	__util$setlogfd(STDOUT_FILENO);
	close(l_pp[1]);
	signal(SIGPIPE, SIG_DFL);
	}

	/* The log descriptor is the read end of a pipe: not opened again for writing through /proc - the writes fail, counted	*/
	{
	UTIL$LOGSTAT	l_s;
	char		l_buf [256];

	CHECK( 0 == pipe(l_pp), "pipe()");
	fcntl(l_pp[0], F_SETFL, O_NONBLOCK);
	__util$setlogfd(l_pp[0]);
	CHECK( 1 & __util$logring_init(0, 0, 0, 0), "logring_init()");
	for ( int i = 0; i < 3; i++ )
		$LOG_FAO(STS$K_INFO, "into the read end !SL", i);
	__util$logflush(200);
	__util$logstat(&l_s);
	__util$logring_end(10);
	__util$setlogfd(STDOUT_FILENO);
	CHECK( (3 <= l_s.ringfail) && (0 >= read(l_pp[0], l_buf, sizeof(l_buf))), "nothing went into the pipe, 3 counted (%llu)",
		(unsigned long long) l_s.ringfail);
	close(l_pp[0]); close(l_pp[1]);
	}
}

int	main (void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	s_quick = getenv("STARLET_LOGRING_QUICK") != NULL;

	printf("== log ring ==\n");

	s_setmsg(&s_msgs[0], LRT$_BAD, "LRT$_BAD", "bad frame !SL !AZ");
	s_setmsg(&s_msgs[1], LRT$_NEW, "LRT$_NEW", "new neighbour !SL");
	s_setmsg(&s_msgs[2], LRT$_ERR, "LRT$_ERR", "error !SL");
	s_setmsg(&s_msgs[3], LRT$_LONG, "LRT$_LONG", "long !AZ");
	for ( int k = 0; k < 10; k++ )
		{
		static char	l_mn [10][80];

		snprintf(l_mn[k], sizeof(l_mn[k]), "LRT$_%c%s", 'A' + k,
			"_A_VERY_LONG_MNEMONIC_OF_A_MESSAGE_TO_FILL_THE_NAME_OF_THE_KEY_UP");
		s_setmsg(&s_msgs[4 + k], ($DEFFAC(LRT$K_FACNO) | $DEFMSG(20 + k) | $DEFSEV(STS$K_INFO)), l_mn[k], "long code !SL");
		}
	s_dsc.msgnr = 4 + 10;
	s_dsc.facno = LRT$K_FACNO;
	s_dsc.msgrec = s_msgs;
	s_dsc.facname = "TFAC";
	__util$inimsg(&s_dsc);

	CHECK( UTIL$S_INVARG == __util$logring_init(1024, 0, 0, 0), "a ring of 1 KiB is refused");
	CHECK( UTIL$S_INVARG == __util$logring_init(0, 0x100, 0, 0), "unknown flags are refused");
	{
	unsigned l_pend = 7;
	CHECK( (1 & __util$logdrain(&l_pend)) && !l_pend, "drain with the ring off: a no-op");
	CHECK( 1 & __util$logflush(10), "flush with the ring off: a no-op");
	}

	s_onoff();
	s_order();
	s_overflow();
	s_errwait();
	s_kinds();
	s_slow();
	s_tty();
	s_fork();
	s_exit();
	s_cut(0);
	s_cut(1);
	s_wrfail();
	s_dup2();
	s_nbpipe();
	s_torn(0);
	s_torn(1);
	s_sumorder();
	s_forksum();
	s_stuckmt();
	s_lossworst();
	s_dgram();
	s_partdup();
	s_errsync();
	s_envoff();
	s_crash();
	s_crash3();
	if ( LRT$K_TSAN && !LRT$K_X86 )			/* TSan on aarch64 keeps the signal context after siglongjmp	*/
		printf("-- a handler of the program which deals with the signal: skipped (TSan, not x86)\n");
	else	s_recover();
	s_abrtgo();
	s_dflmatrix();
	s_endrace();
	s_review6();
	s_review7();
	s_errspam();

	TEST_DONE();
}

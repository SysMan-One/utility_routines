/*
**++
**
**  FACILITY:  starlet - regression tests
**
**  ABSTRACT:	$SCAN_FAO and its routines (scanfao.c), on well-formed and malformed inputs.  Every case
**	runs through the interpreter (__util$scan_faol) AND the compiled form (__util$scan_fao_compile +
**	__util$scan_fao_runl); both must agree on the status and the offset.  The input is copied into
**	an exact-size heap block with no NUL: a read past it is an AddressSanitizer error.
**	Groups: unsigned, signed, hex/octal/arrays, blanks/literals/line ends, the !%# comment, the
**	case of literals, strings, addresses (the IPv6 parser against inet_pton() too), control-string
**	and parameter errors, realistic lines, the call sites of the design, the macros and the typed
**	wrappers, the condition values, a compiled program shared by threads; 1.9.1: the skip prefix !-,
**	the word end !., the program in the caller's storage ($SCAN_PROG, __util$scan_fao_nops, FAO$K_PRGOVF).
**	The compiled form of every case runs from a heap array of exactly the elements __util$scan_fao_nops()
**	counts: a write past the capacity is an AddressSanitizer error too.
**
**  MODULE:  test_scan_fao.c
**
**  AUTHORS: RRL
**
**  CREATION DATE:  28-NOV-2026
**
**--
*/

#define __MODULE__ "TST$"

#include "starlet.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#ifndef	_WIN32
#include <arpa/inet.h>
#include <pthread.h>
#endif

#include "test_harness.h"

#define	P(x)	((fao_prm_t) (uintptr_t) (x))
#define	ANY	((size_t) -1)

static const char *t_sts (int s)
{
	switch ( s )
		{
		case STS$K_SUCCESS:	return "SUCCESS";
		case STS$K_ERROR:	return "ERROR";
		case FAO$K_NOMATCH:	return "NOMATCH";
		case FAO$K_BADFLD:	return "BADFLD";
		case FAO$K_RANGE:	return "RANGE";
		case FAO$K_TRAIL:	return "TRAIL";
		case FAO$K_EOS:		return "EOS";
		case FAO$K_TOOLONG:	return "TOOLONG";
		case FAO$K_BADDIR:	return "BADDIR";
		case FAO$K_NOPRM:	return "NOPRM";
		case FAO$K_PRGOVF:	return "PRGOVF";
		default:		return "?";
		}
}

/* Run both forms on an exact-size copy of a_txt (a_len bytes); return the interpreter's status, check the two agree */
static int t_scan (int a_line, const char *a_ctl, const char *a_txt, size_t a_len, size_t *a_pos, const fao_prm_t *a_prm, int a_n)
{
size_t	l_p1 = 99999, l_p2 = 99999, l_cp = 0, l_np = 88888;
char	*l_buf = malloc (a_len ? a_len : 1);
int	l_s1, l_s2, l_sc, l_sn;
unsigned l_nops = 0;
SCAN$OP	*l_ops;
SCAN$PROGHDR l_prog;

	memcpy (l_buf, a_txt, a_len);

	l_s1 = __util$scan_faol (a_ctl, l_buf, a_len, &l_p1, a_prm, a_n);

	/* The count first, then a program of exactly that capacity on the heap */
	l_sn = __util$scan_fao_nops (a_ctl, &l_nops, &l_np);
	if ( !(1 & l_sn) )				/* A bad control string: room enough, compile must find it too */
		l_nops = SCAN$K_MAXOPS;
	l_ops = malloc ((l_nops ? l_nops : 1) * sizeof(SCAN$OP));
	l_prog.nops = 77; l_prog.cap = (uint16_t) l_nops; l_prog.ops = l_ops;

	if ( 1 & (l_sc = __util$scan_fao_compile (a_ctl, &l_prog, &l_cp)) )
		l_s2 = __util$scan_fao_runl (&l_prog, l_buf, a_len, &l_p2, a_prm, a_n);
	else	l_s2 = FAO$K_BADDIR, l_p2 = l_p1;		/* A bad directive: the interpreter may fail later, at it */

	CHECK( (l_s1 == l_s2) && ((l_s1 == FAO$K_BADDIR) || (l_p1 == l_p2)),
		"line %d: interpreter %s/%zu, compiled %s/%zu for \"%s\"", a_line, t_sts (l_s1), l_p1, t_sts (l_s2), l_p2, a_ctl);
	CHECK( (1 & l_sn) ? ((l_sc == STS$K_SUCCESS) && (l_prog.nops == l_nops)) : ((l_sc == l_sn) && (l_np == l_cp) && !l_prog.nops),
		"line %d: nops %s/%u at %zu, compile %s/%u at %zu for \"%s\"", a_line, t_sts (l_sn), l_nops, l_np, t_sts (l_sc), l_prog.nops, l_cp, a_ctl);

	free (l_ops);
	free (l_buf);
	*a_pos = l_p1;

	return	l_s1;
}

#define	EXPECTN(ctl, txt, len, sts, pos, ...)	do {							\
	fao_prm_t l_prm [] = { 0, ##__VA_ARGS__ };							\
	size_t	l_pos;											\
	int	l_s = t_scan (__LINE__, ctl, txt, len, &l_pos, l_prm + 1, (int) (sizeof(l_prm) / sizeof(l_prm[0])) - 1);	\
	CHECK( (l_s == (sts)) && (((pos) == ANY) || (l_pos == (size_t) (pos))),				\
		"line %d: \"%s\" on \"%s\" -> %s at %zu, expected %s at %zd",				\
		__LINE__, ctl, txt, t_sts (l_s), l_pos, t_sts (sts), (ssize_t) (pos));			\
	} while (0)

#define	EXPECT(ctl, txt, sts, pos, ...)	EXPECTN(ctl, txt, strlen (txt), sts, pos, ##__VA_ARGS__)

/* ------------------------------------------------------------------------------------------------------------ */

static void t_numbers (void)
{
uint8_t		b, b2, key [32], arr [4];
uint16_t	w, wa [2];
uint32_t	l;
uint64_t	q;
int8_t		sb;
int32_t		sl;
int64_t		sq;
static const char	s_key [] = "000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F";

	printf ("[1] unsigned decimal, widths, limits\n");
	EXPECT ("!UL", "4294967295", STS$K_SUCCESS, 10, P(&l));		CHECK( l == 4294967295u, "UL max");
	EXPECT ("!UL", "4294967296", FAO$K_RANGE, 0, P(&l));
	EXPECT ("!UL", "4294967297", FAO$K_RANGE, 0, P(&l));		/* sscanf %u gives 1 here (glibc) */
	EXPECT ("!UQ", "18446744073709551615", STS$K_SUCCESS, 20, P(&q));	CHECK( q == UINT64_MAX, "UQ max");
	EXPECT ("!UQ", "18446744073709551616", FAO$K_RANGE, 0, P(&q));
	EXPECT ("!UQ", "99999999999999999999999", FAO$K_RANGE, 0, P(&q));
	EXPECT ("!UQ{18446744073709551610,18446744073709551615}", "18446744073709551612", STS$K_SUCCESS, 20, P(&q));	/* a limit beyond INT64_MAX */
	EXPECT ("!UQ{18446744073709551610,18446744073709551615}", "18446744073709551609", FAO$K_RANGE, 0, P(&q));
	EXPECT ("!UQ{0,18446744073709551616}", "1", FAO$K_BADDIR, ANY, P(&q));
	EXPECT ("!UB", "255", STS$K_SUCCESS, 3, P(&b));			CHECK( b == 255, "UB 255");
	EXPECT ("!UB", "256", FAO$K_RANGE, 0, P(&b));
	EXPECT ("!UB", "0007", STS$K_SUCCESS, 4, P(&b));		CHECK( b == 7, "UB 0007 is decimal 7");
	EXPECT ("!UL", " 5", FAO$K_BADFLD, 0, P(&l));			/* no blank skipping */
	EXPECT ("!UL", "+5", FAO$K_BADFLD, 0, P(&l));			/* no sign on unsigned */
	EXPECT ("!UL", "-1", FAO$K_BADFLD, 0, P(&l));			/* strtoul gives ULONG_MAX */
	EXPECT ("!UL", "", FAO$K_EOS, 0, P(&l));
	EXPECT ("!UL", "12x", FAO$K_TRAIL, 2, P(&l));			/* atoi gives 12 */
	EXPECT ("!UL!+", "12x", STS$K_SUCCESS, 2, P(&l));		CHECK( l == 12, "!+ leaves the rest");
	EXPECT ("!ZL", "42", STS$K_SUCCESS, 2, P(&l));			CHECK( l == 42, "!ZL as !UL");
	EXPECT ("!UB{1,63}.!UW{1,1023}", "1.17", STS$K_SUCCESS, 4, P(&b), P(&w));	CHECK( (b == 1) && (w == 17), "netid");
	EXPECT ("!UB{1,63}.!UW{1,1023}", "64.1", FAO$K_RANGE, 0, P(&b), P(&w));
	EXPECT ("!UB{1,63}.!UW{1,1023}", "4294967297.1", FAO$K_RANGE, 0, P(&b), P(&w));	/* ACS/TTR-Dev netid bug */
	EXPECT ("!UB{1,63}.!UW{1,1023}", "1.0", FAO$K_RANGE, 2, P(&b), P(&w));
	EXPECT ("!UB{1,63}.!UW{1,1023}", "1. 2", FAO$K_BADFLD, 2, P(&b), P(&w));
	EXPECT ("!UB{1,63}.!UW{1,1023}", "1", FAO$K_EOS, 1, P(&b), P(&w));
	EXPECT ("!UB{1,63}.!UW{1,1023}", "1,2", FAO$K_NOMATCH, 1, P(&b), P(&w));
	EXPECT ("!UL{#,#}", "70000", FAO$K_RANGE, 0, 1, 65535, P(&l));
	EXPECT ("!UL{#,#}", "8080", STS$K_SUCCESS, 4, 1, 65535, P(&l));	CHECK( l == 8080, "{#,#}");
	EXPECT ("!UL{#,#}", "1", FAO$K_BADDIR, ANY, 5, 2, P(&l));	/* lo > hi from the parameters */
	EXPECT ("!UB{#,#}", "1", FAO$K_BADDIR, ANY, 0, 256, P(&b));	/* hi beyond the type from the parameters */
	EXPECT ("!UB{0,300}", "1", FAO$K_BADDIR, ANY, P(&b));		/* limit beyond the type */
	EXPECT ("!UB{-1,3}", "1", FAO$K_BADDIR, ANY, P(&b));		/* negative limit of an unsigned field */
	EXPECT ("!2UB!2UB", "1231", STS$K_SUCCESS, 4, P(&b), P(&b2));	CHECK( (b == 12) && (b2 == 31), "two widths");
	EXPECT ("!2UB", "1", FAO$K_EOS, 1, P(&b));
	EXPECT ("!2UB", "1a", FAO$K_BADFLD, 1, P(&b));
	EXPECT ("!3UW", "12345", FAO$K_TRAIL, 3, P(&w));
	EXPECT ("!UL", "5", STS$K_SUCCESS, 1, P(NULL));			/* NULL destination: checked only */
	b = 0x5A;
	EXPECT ("!UB{1,9}", "10", FAO$K_RANGE, 0, P(&b));		CHECK( b == 0x5A, "a refused field leaves its destination");

	printf ("[2] signed decimal\n");
	EXPECT ("!SB", "-128", STS$K_SUCCESS, 4, P(&sb));		CHECK( sb == -128, "SB min");
	EXPECT ("!SB", "128", FAO$K_RANGE, 0, P(&sb));
	EXPECT ("!SB", "-129", FAO$K_RANGE, 0, P(&sb));
	EXPECT ("!SL", "-2147483648", STS$K_SUCCESS, 11, P(&sl));	CHECK( sl == INT32_MIN, "SL min");
	EXPECT ("!SQ", "-9223372036854775808", STS$K_SUCCESS, 20, P(&sq));	CHECK( sq == INT64_MIN, "SQ min");
	EXPECT ("!SQ", "9223372036854775807", STS$K_SUCCESS, 19, P(&sq));	CHECK( sq == INT64_MAX, "SQ max");
	EXPECT ("!SQ", "9223372036854775808", FAO$K_RANGE, 0, P(&sq));
	EXPECT ("!SQ", "-9223372036854775809", FAO$K_RANGE, 0, P(&sq));
	EXPECT ("!SQ", "-0", STS$K_SUCCESS, 2, P(&sq));			CHECK( sq == 0, "-0");
	EXPECT ("!SL", "+1", FAO$K_BADFLD, 0, P(&sl));
	EXPECT ("!SL", "-", FAO$K_EOS, 1, P(&sl));
	EXPECT ("!SL", "--1", FAO$K_BADFLD, 1, P(&sl));
	EXPECT ("!SL{-40,85}", "-41", FAO$K_RANGE, 0, P(&sl));
	EXPECT ("!SL{-40,85}", "-40", STS$K_SUCCESS, 3, P(&sl));	CHECK( sl == -40, "SL{-40,85}");
	EXPECT ("!SL{#,#}", "-41", FAO$K_RANGE, 0, -40, 85, P(&sl));	/* a negative limit through the parameter list */
	EXPECT ("!SQ{-9223372036854775808,0}", "-9223372036854775808", STS$K_SUCCESS, 20, P(&sq));
	EXPECT ("!SB{-129,0}", "1", FAO$K_BADDIR, ANY, P(&sb));
	EXPECT ("!2SB", "-05", STS$K_SUCCESS, 3, P(&sb));		CHECK( sb == -5, "the width counts the digits after '-'");

	printf ("[3] hexadecimal, octal, arrays\n");
	EXPECT ("!XL", "DeadBeef", STS$K_SUCCESS, 8, P(&l));		CHECK( l == 0xdeadbeef, "XL");
	EXPECT ("!XQ", "ffffffffffffffff", STS$K_SUCCESS, 16, P(&q));	CHECK( q == UINT64_MAX, "XQ max");
	EXPECT ("!XQ", "10000000000000000", FAO$K_RANGE, 0, P(&q));
	EXPECT ("!XL", "0x10", FAO$K_TRAIL, 1, P(&l));			/* no 0x prefix */
	EXPECT ("!XL", "1DeadBeef", FAO$K_RANGE, 0, P(&l));
	EXPECT ("!2XB", " a", FAO$K_BADFLD, 0, P(&b));			/* sscanf %2x takes it as 0x0a */
	EXPECT ("!2XB", "-1", FAO$K_BADFLD, 0, P(&b));			/* sscanf %2x takes it as 0xffffffff */
	EXPECT ("!2XB", "+f", FAO$K_BADFLD, 0, P(&b));
	EXPECT ("!2XB", "a", FAO$K_EOS, 1, P(&b));
	EXPECT ("!OW", "177777", STS$K_SUCCESS, 6, P(&w));		CHECK( w == 0xffff, "OW");
	EXPECT ("!OW", "8", FAO$K_BADFLD, 0, P(&w));
	EXPECT ("!OQ", "1777777777777777777777", STS$K_SUCCESS, 22, P(&q));	CHECK( q == UINT64_MAX, "OQ max");
	EXPECT ("!OQ", "2000000000000000000000", FAO$K_RANGE, 0, P(&q));
	memset (key, 0xEE, sizeof(key));
	EXPECT ("!2XB[32]", s_key, STS$K_SUCCESS, 64, P(key));		CHECK( (key[0] == 0) && (key[10] == 0x0a) && (key[31] == 0x1f), "key");
	memset (key, 0xEE, sizeof(key));
	EXPECT ("!2XB[32]", "000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1", FAO$K_EOS, 63, P(key));
	CHECK( key[0] == 0xEE, "a refused key writes nothing");
	EXPECT ("!2XB[32]", "000102030405060708090a0b0c0d0e0f 01112131415161718191A1B1C1D1E1F", FAO$K_BADFLD, 32, P(key));
	CHECK( key[0] == 0xEE, "a key with a blank writes nothing");
	EXPECT ("!2XB[32]", "000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F0", FAO$K_TRAIL, 64, P(key));
	EXPECT ("!2XB[32]!_!+", "000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F  # comment", STS$K_SUCCESS, 66, P(key));
	EXPECT ("!2XB[#]", "0a0b", STS$K_SUCCESS, 4, 2, P(arr));	CHECK( (arr[0] == 10) && (arr[1] == 11), "[#]");
	EXPECT ("!2XB[#]", "0a0b", FAO$K_BADDIR, ANY, 0, P(arr));	/* [#] of 0 */
	EXPECT ("!2XB[#]", "0a0b", FAO$K_BADDIR, ANY, 257, P(arr));	/* [#] past SCAN$K_MAXRPT */
	EXPECT ("!UB{1,9}[4]", "1234", FAO$K_RANGE, 0, P(arr));		/* free width: the first element eats all four digits */
	memset (arr, 0xEE, sizeof(arr));
	EXPECT ("!1UB{1,9}[4]", "1204", FAO$K_RANGE, 2, P(arr));	CHECK( arr[0] == 0xEE, "a refused array writes nothing");
	EXPECT ("!1UB{1,9}[4]", "1234", STS$K_SUCCESS, 4, P(arr));	CHECK( arr[3] == 4, "[4] of !1UB");
	EXPECT ("!4XW[2]", "beef0001", STS$K_SUCCESS, 8, P(wa));	CHECK( (wa[0] == 0xbeef) && (wa[1] == 1), "[2] of !4XW");
	EXPECT ("!2XB{0,127}[2]", "7f80", FAO$K_RANGE, 2, P(arr));	/* the slow path of [n] with limits */
	EXPECT ("!1UB{0,5}[3]", "129", FAO$K_RANGE, 2, P(arr));		/* RANGE of [n]: the start of the failing element */
	{
	uint64_t	qa [3];
	int64_t		sa [2];

	EXPECT ("!16XQ[3]", "0123456789abcdef" "fedcba9876543210" "0000000000000001", STS$K_SUCCESS, 48, P(qa));
	CHECK( (qa[0] == 0x0123456789abcdefULL) && (qa[1] == 0xfedcba9876543210ULL) && (qa[2] == 1), "[3] of !16XQ");
	EXPECT ("!SQ[2]", "-5", FAO$K_EOS, 2, P(sa));
	}
}

static void t_text (void)
{
uint32_t	l;
uint8_t		b, key [32];

	printf ("[4] blanks, literals, line ends\n");
	EXPECT ("threshold !UL{1,16}", "threshold 2", STS$K_SUCCESS, 11, P(&l));	CHECK( l == 2, "threshold");
	EXPECT ("threshold !UL{1,16}", "threshold  2", FAO$K_BADFLD, 10, P(&l));
	EXPECT ("threshold!_!UL{1,16}", "threshold  2", STS$K_SUCCESS, 12, P(&l));
	EXPECT ("threshold!_!UL{1,16}", "threshold\t2", STS$K_SUCCESS, 11, P(&l));
	EXPECT ("threshold!_!UL{1,16}", "threshold2", FAO$K_NOMATCH, 9, P(&l));
	EXPECT ("threshold!_!UL{1,16}", "threshold -1", FAO$K_BADFLD, 10, P(&l));	/* atoi: (size_t) -1 */
	EXPECT ("threshold!_!UL{1,16}", "threshold 99999999999", FAO$K_RANGE, 10, P(&l));
	EXPECT ("threshold!_!UL{1,16}", "threshold 3x", FAO$K_TRAIL, 11, P(&l));
	EXPECT ("threshold!_!UL{1,16}!0_!/", "threshold 3 \r\n", STS$K_SUCCESS, 14, P(&l));
	EXPECT ("threshold!_!UL{1,16}!0_!/", "threshold 3", STS$K_SUCCESS, 11, P(&l));
	EXPECT ("!UL!/", "3\rx", FAO$K_NOMATCH, 1, P(&l));		/* a CR not before a LF: at the CR */
	EXPECT ("!UL!/x", "3\nx", STS$K_SUCCESS, 3, P(&l));
	EXPECT ("!UL!/", "3\r", STS$K_SUCCESS, 2, P(&l));		/* a CR at the end of the input */
	EXPECT ("thresh", "threshold", FAO$K_TRAIL, 6);
	EXPECT ("threshold", "thresh", FAO$K_EOS, 6);
	EXPECT ("threshold", "threXhold", FAO$K_NOMATCH, 4);
	EXPECT ("a!!b", "a!b", STS$K_SUCCESS, 3);
	EXPECT ("!UL!1*{", "5{", STS$K_SUCCESS, 2, P(&l));
	EXPECT ("!3*-", "---", STS$K_SUCCESS, 3);
	EXPECT ("!3*-", "--+", FAO$K_NOMATCH, 2);
	EXPECT ("!3*-", "--", FAO$K_EOS, 2);
	EXPECT ("!2_x", " x", FAO$K_NOMATCH, 1);
	EXPECT ("!2_x", "  x", STS$K_SUCCESS, 3);
	EXPECT ("!0_x", "x", STS$K_SUCCESS, 1);
	EXPECT ("!_", "", FAO$K_EOS, 0);
	EXPECT ("", "", STS$K_SUCCESS, 0);
	EXPECT ("", "x", FAO$K_TRAIL, 0);

	printf ("[5] !%%# - blanks, a comment, a line end\n");
	EXPECT ("!2XB[32]!%#", "000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F  # the node key\r\n", STS$K_SUCCESS, 82, P(key));
	EXPECT ("!2XB[32]!%#", "000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F", STS$K_SUCCESS, 64, P(key));
	EXPECT ("!2XB[32]!%#", "000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F0", FAO$K_NOMATCH, 64, P(key));
	EXPECT ("!2XB[32]!%#", "000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F x", FAO$K_NOMATCH, 65, P(key));
	EXPECT ("threshold!_!UL{1,16}!%#", "threshold 3#no blank needed", STS$K_SUCCESS, 27, P(&l));
	EXPECT ("threshold!_!UL{1,16}!%#", "threshold 3 \t", STS$K_SUCCESS, 13, P(&l));
	EXPECT ("threshold!_!UL{1,16}!%#", "threshold 3 # c\n", STS$K_SUCCESS, 16, P(&l));
	EXPECT ("!UB!%#!UB", "1 # c\n2", STS$K_SUCCESS, 7, P(&b), P(&b));	/* !%# then the next line */
	EXPECT ("!UB!%#", "1 # c\rx", FAO$K_NOMATCH, 5, P(&b));
	EXPECT ("!3%#", "x", FAO$K_BADDIR, ANY);
	{
	ASC	l_asc;

	EXPECT ("name=!AC!%#", "name=value# comment", STS$K_SUCCESS, 19, P(&l_asc));	/* the string stops at '#' */
	CHECK( (l_asc.len == 5) && !memcmp (l_asc.sts, "value", 6), "!AC before !%%# stops at '#'");
	}

	printf ("[6] literals: ASCII letters in either case, every other byte exactly\n");
	EXPECT ("threshold!_!UL", "THRESHOLD 2", STS$K_SUCCESS, 11, P(&l));
	EXPECT ("threshold!_!UL", "Threshold 2", STS$K_SUCCESS, 11, P(&l));
	EXPECT ("THRESHOLD!_!UL", "threshold 2", STS$K_SUCCESS, 11, P(&l));
	EXPECT ("ThReShOlD!_!UL", "tHrEsHoLd 2", STS$K_SUCCESS, 11, P(&l));	CHECK( l == 2, "mixed case keyword");
	EXPECT ("threshold!_!UL", "thresHolt 2", FAO$K_NOMATCH, 8, P(&l));	/* a letter that differs: at it */
	EXPECT ("threshold!_!UL", "Xhreshold 2", FAO$K_NOMATCH, 0, P(&l));
	EXPECT ("CRC32=!UL", "crc32=7", STS$K_SUCCESS, 7, P(&l));
	EXPECT ("x", "X", STS$K_SUCCESS, 1);				/* the one-byte path */
	EXPECT ("x", "Y", FAO$K_NOMATCH, 0);
	EXPECT ("!3*z", "zZz", STS$K_SUCCESS, 3);			/* !n*c too */
	EXPECT ("!3*Z", "zzy", FAO$K_NOMATCH, 2);
	EXPECT ("a@b", "a`b", FAO$K_NOMATCH, 1);			/* '@' (0x40) and '`' (0x60) are not letters */
	EXPECT ("a[b", "a{b", FAO$K_NOMATCH, 1);			/* '[' / '{' */
	EXPECT ("a_b", "a\x7f" "b", FAO$K_NOMATCH, 1);			/* '_' / DEL */
	EXPECT ("a^b", "a~b", FAO$K_NOMATCH, 1);			/* '^' / '~' */
	EXPECT ("k=1", "K=1", STS$K_SUCCESS, 3);
	EXPECT ("k=1", "K:1", FAO$K_NOMATCH, 1);
	EXPECT ("\xc4\x80", "\xc4\x80", STS$K_SUCCESS, 2);		/* a UTF-8 byte: exactly */
	EXPECT ("\xc4\x80", "\xe4\x80", FAO$K_NOMATCH, 0);		/* 0xc4 / 0xe4 differ by 0x20 but are not ASCII letters */
	EXPECT ("[!%6]", "[::1]", STS$K_SUCCESS, 5, P(NULL));
	{
	ASC	l_asc;
	uint16_t l_w;

	EXPECT ("!ACx!UW", "fooX12", STS$K_SUCCESS, 6, P(&l_asc), P(&l_w));	/* the stop byte in either case too */
	CHECK( (l_asc.len == 3) && (l_w == 12), "the string stops at X for an x of the control string");
	EXPECT ("!ACX!UW", "fooxbarX7", FAO$K_BADFLD, 4, P(&l_asc), P(&l_w));	/* stops at the first x of either case */
	EXPECT ("!AC=!UW", "a=1", STS$K_SUCCESS, 3, P(&l_asc), P(&l_w));
	}
}

static void t_strings (void)
{
ASC		asc;
char		buf [16], dbuf [8];
size_t		n;
fao_desc_t	dsc;
uint16_t	w;
uint8_t		b;

	printf ("[7] strings\n");
	EXPECT ("!AC:!UW", "www.example.com:8443", STS$K_SUCCESS, 20, P(&asc), P(&w));
	CHECK( (asc.len == 15) && !memcmp (asc.sts, "www.example.com", 16) && (w == 8443), "host:port");
	EXPECT ("!AC:!UW", "www.example.com:84430", FAO$K_RANGE, 16, P(&asc), P(&w));
	EXPECT ("!AC:!UW", ":80", FAO$K_BADFLD, 0, P(&asc), P(&w));
	EXPECT ("!AC:!UW", "host", FAO$K_EOS, 4, P(&asc), P(&w));		/* no port: EOS right after the name */
	EXPECT ("!AC!_!AC", "CONNECT host:443", STS$K_SUCCESS, 16, P(&asc), P(&asc));
	EXPECT ("!AC", "", FAO$K_EOS, 0, P(&asc));
	EXPECTN ("!AC", "ab\0cd", 5, FAO$K_TRAIL, 2, P(&asc));			/* a NUL ends a string */
	{
	char	l_long [300];

	memset (l_long, 'a', 255); l_long [255] = '\0';
	EXPECT ("!AC", l_long, FAO$K_TOOLONG, 0, P(&asc));			/* 255 > ASC$K_SZ - 1 */
	l_long [254] = '\0';
	EXPECT ("!AC", l_long, STS$K_SUCCESS, 254, P(&asc));		CHECK( (asc.len == 254) && !asc.sts [254], "ASC of 254");
	}
	EXPECT ("!AZ", "0123456789abcdef", FAO$K_TOOLONG, 0, 16, P(buf));	/* needs 17 with the NUL */
	EXPECT ("!AZ", "0123456789abcde", STS$K_SUCCESS, 15, 16, P(buf));	CHECK( !strcmp (buf, "0123456789abcde"), "!AZ");
	EXPECT ("!AZ", "x", FAO$K_TOOLONG, 0, 0, P(buf));			/* cap 0 */
	EXPECT ("!AD=!AD", "key=val", STS$K_SUCCESS, 7, 16, P(buf), P(&n), 8, P(dbuf), P(NULL));
	CHECK( (n == 3) && !strcmp (dbuf, "val") && !strcmp (buf, "key"), "!AD=!AD");
	dsc.dsc$w_length = sizeof(dbuf); dsc.dsc$a_pointer = dbuf;
	EXPECT ("!AS", "12345678", STS$K_SUCCESS, 8, P(&dsc));		CHECK( dsc.dsc$w_length == 8, "!AS length");
	dsc.dsc$w_length = 4;
	EXPECT ("!AS", "12345", FAO$K_TOOLONG, 0, P(&dsc));		CHECK( dsc.dsc$w_length == 4, "!AS refused, unchanged");
	EXPECT ("!4AC!UB", "AB D7", STS$K_SUCCESS, 5, P(&asc), P(&b));	CHECK( (asc.len == 4) && (b == 7), "!4AC takes any bytes");
	EXPECT ("!4AC", "AB", FAO$K_EOS, 2, P(&asc));
	EXPECT ("!AC!!x", "ab!x", STS$K_SUCCESS, 4, P(&asc));		CHECK( asc.len == 2, "stops at the ! of !!");
	EXPECT ("!AC!3*-", "ab---", STS$K_SUCCESS, 5, P(&asc));		CHECK( asc.len == 2, "stops at the c of !n*c");
	EXPECT ("!AC", "ab", STS$K_SUCCESS, 2, P(NULL));			/* NULL: checked only */
	EXPECT ("!AZ", "ab", STS$K_SUCCESS, 2, 3, P(NULL));			/* NULL: checked only */

	/* A dry run (NULL destination) gives the status of the real one: the capacity is checked all the same */
	EXPECT ("!AZ", "ab", FAO$K_TOOLONG, 0, 2, P(NULL));			/* cap 2 holds "a" and the NUL only */
	EXPECT ("!AZ", "ab", FAO$K_TOOLONG, 0, 2, P(buf));			/* the real run agrees */
	EXPECT ("!AD", "abcd", FAO$K_TOOLONG, 0, 4, P(NULL), P(&n));
	n = 99;
	EXPECT ("!AD", "abc", STS$K_SUCCESS, 3, 4, P(NULL), P(&n));		CHECK( n == 3, "!AD with a NULL buffer still stores the length (%zu)", n);
	{
	char	l_long [300];

	memset (l_long, 'a', 255); l_long [255] = '\0';
	EXPECT ("!AC", l_long, FAO$K_TOOLONG, 0, P(NULL));			/* 255 > ASC$K_SZ - 1, dry run too */
	}
	dsc.dsc$w_length = 4; dsc.dsc$a_pointer = NULL;
	EXPECT ("!AS", "12345", FAO$K_TOOLONG, 0, P(&dsc));			/* a descriptor without a buffer: checked */
	CHECK( dsc.dsc$w_length == 4, "!AS dry run refused, unchanged");
	EXPECT ("!AS", "123", STS$K_SUCCESS, 3, P(&dsc));			CHECK( dsc.dsc$w_length == 3, "!AS dry run gets the length");
	EXPECT ("!AS", "12345", STS$K_SUCCESS, 5, P(NULL));			/* no descriptor: no capacity to check */
	dsc.dsc$a_pointer = dbuf;
}

#ifndef	_WIN32
/*
**  A string that inet_pton() took but that RFC 4291 does not allow: a group of more than 4 hex digits ("0ffff"),
**  an octet of the dotted quad with a leading zero ("0192", "00"; RFC 3986 dec-octet: a leading zero reads as
**  octal to inet_aton()), a single ':' after the last group ("1:2:3:4:5:6:7:8:").  glibc refuses all of them,
**  the inet_pton() of macOS (the older BIND code: a group is checked by its value, not by its digits; an octet
**  with no leading-zero check) takes the first two - the CI of 3-DEC-2026, 582 strings of 400000.  The
**  scanner follows RFC 4291 and glibc; on such a string it must refuse.  Called only for a string inet_pton()
**  accepted, so the rest of it is well-formed.  Returns 1 - a form that only a lax inet_pton() takes.
*/
static int t_ip6_lax (const char *a_txt)
{
const char	*l_tok = a_txt;

	for ( const char *p = a_txt; ; p++ )
		{
		if ( (*p != ':') && (*p != '\0') )
			continue;

		if ( memchr (l_tok, '.', p - l_tok) )		/* the dotted quad: each octet */
			{
			for ( const char *o = l_tok; o < p; )
				{
				const char *l_end = memchr (o, '.', p - o);

				if ( !l_end )
					l_end = p;

				if ( ((l_end - o) > 1) && (*o == '0') )
					return	1;

				o = l_end + 1;
				}
			}
		else if ( (p - l_tok) > 4 )
			return	1;

		if ( (*p == ':') && (p > l_tok) && (p[1] == '\0') )
			return	1;

		if ( *p == '\0' )
			return	0;

		l_tok = p + 1;
		}
}

/*
**  The IPv6 parser against inet_pton(AF_INET6): random strings over the IPv6 alphabet, and mutations of good
**  addresses.  Both must accept the same strings and give the same octets; a string that inet_pton() takes
**  only for being laxer than RFC 4291 (t_ip6_lax, macOS) the scanner must refuse.
*/
static void t_ip6_pton (void)
{
static const char s_alpha [] = "0123456789abcdefABCDEF:::::....g";
static const char *s_good [] = { "::", "::1", "1::", "fe80::1", "2001:db8::8:800:200c:417a", "1:2:3:4:5:6:7:8",
	"::ffff:192.168.1.10", "64:ff9b::1.2.3.4", "1:2:3:4:5:6:1.2.3.4", "0:0:0:0:0:0:0:0", "ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff",
	"1:2:3:4:5:6:7::", "::2:3:4:5:6:7:8", "a:b::c:d", "::0.0.0.0" };
char		l_txt [64];
uint8_t		l_a [16], l_b [16];
unsigned	l_seed = 12345, l_bad = 0, l_good = 0, l_lax = 0, l_ok;
size_t		l_n, l_pos;
int		l_s, l_r;

	printf ("[9] !%%6 against inet_pton()\n");

	for ( int i = 0; i < 400000; i++ )
		{
		l_seed = l_seed * 1103515245u + 12345u;

		if ( i & 1 )				/* a random string */
			{
			l_n = (l_seed >> 16) % 46;

			for ( size_t k = 0; k < l_n; k++ )
				{
				l_seed = l_seed * 1103515245u + 12345u;
				l_txt [k] = s_alpha [(l_seed >> 16) % (sizeof(s_alpha) - 1)];
				}
			}
		else	{				/* a good address with one byte changed, dropped or doubled */
			const char *l_g = s_good [(l_seed >> 16) % (sizeof(s_good) / sizeof(s_good[0]))];
			size_t	l_gl = strlen (l_g), l_at;

			l_seed = l_seed * 1103515245u + 12345u;
			l_at = (l_seed >> 16) % (l_gl + 1);
			memcpy (l_txt, l_g, l_gl);
			l_n = l_gl;

			l_seed = l_seed * 1103515245u + 12345u;

			switch ( (l_seed >> 16) % 4 )
				{
				case 0:	if ( l_at < l_gl ) l_txt [l_at] = s_alpha [(l_seed >> 20) % (sizeof(s_alpha) - 1)]; break;
				case 1:	if ( l_at < l_gl ) { memmove (l_txt + l_at, l_txt + l_at + 1, l_gl - l_at - 1); l_n--; } break;
				case 2:	if ( l_gl < 45 ) { memmove (l_txt + l_at + 1, l_txt + l_at, l_gl - l_at); l_txt [l_at] = s_alpha [(l_seed >> 20) % (sizeof(s_alpha) - 1)]; l_n++; } break;
				default: break;
				}
			}

		l_txt [l_n] = '\0';
		memset (l_a, 0x11, 16); memset (l_b, 0x22, 16);

		l_r = inet_pton (AF_INET6, l_txt, l_b);
		l_s = __util$scan_faol ("!%6", l_txt, l_n, &l_pos, (fao_prm_t []) { P(l_a) }, 1);

		/* A string with a 'g' is not a run of the IPv6 alphabet: the scanner may stop at it (TRAIL); pton refuses it */
		if ( (l_r == 1) && t_ip6_lax (l_txt) )
			{
			l_lax++;
			l_ok = (l_s != STS$K_SUCCESS);
			}
		else	{
			l_ok = (l_r == 1) ? ((l_s == STS$K_SUCCESS) && !memcmp (l_a, l_b, 16)) : (l_s != STS$K_SUCCESS);

			if ( l_r == 1 )
				l_good++;
			}

		if ( !l_ok && (l_bad++ < 10) )
			CHECK( 0, "!%%6 \"%s\": scanner %s, inet_pton %d%s", l_txt, t_sts (l_s), l_r, (l_r == 1) && t_ip6_lax (l_txt) ? " (not RFC 4291)" : "");
		}

	CHECK( !l_bad, "!%%6 and inet_pton() disagree on %u of 400000 strings", l_bad);
	CHECK( l_good > 10000, "too few good addresses in the mix (%u)", l_good);
	printf ("    %u good addresses among 400000 strings", l_good);
	if ( l_lax )
		printf (", %u more taken by inet_pton() only for being laxer than RFC 4291 (refused by the scanner)", l_lax);
	printf ("\n");
}
#endif

static void t_addresses (void)
{
uint8_t		mac [6], ip [4], ip6 [16], uu [16], b;
uint16_t	w;

	printf ("[8] addresses\n");
	EXPECT ("!%I", "192.168.55.67", STS$K_SUCCESS, 13, P(ip));	CHECK( (ip[0] == 192) && (ip[3] == 67), "!%%I");
	EXPECT ("!%I/!UB{0,32}", "10.0.0.0/8", STS$K_SUCCESS, 10, P(ip), P(&b));
	EXPECT ("!%I/!UB{0,32}", "10.0.0.0/33", FAO$K_RANGE, 9, P(ip), P(&b));
	EXPECT ("!%I", "256.1.1.1", FAO$K_BADFLD, 0, P(ip));
	EXPECT ("!%I", "01.1.1.1", FAO$K_BADFLD, 0, P(ip));
	EXPECT ("!%I", "0.0.0.0", STS$K_SUCCESS, 7, P(ip));
	EXPECT ("!%I", "1.1.1", FAO$K_EOS, 5, P(ip));
	EXPECT ("!%I", "1.1.1.1.", FAO$K_TRAIL, 7, P(ip));
	EXPECT ("!%I", "1.1. 1.1", FAO$K_BADFLD, 4, P(ip));
	EXPECT ("!%I", "1.1.1.1234", FAO$K_BADFLD, 6, P(ip));
	EXPECT ("!%M", "08:00:2b:E5:44:02", STS$K_SUCCESS, 17, P(mac));	CHECK( (mac[2] == 0x2b) && (mac[5] == 2), "!%%M");
	EXPECT ("!%M", "08-00-2b-E5-44-02", STS$K_SUCCESS, 17, P(mac));
	EXPECT ("!%M", "08-00:2b-E5-44-02", FAO$K_BADFLD, 5, P(mac));	/* mixed separators */
	EXPECT ("!%M", "08.00.2b.E5.44.02", FAO$K_BADFLD, 2, P(mac));	/* a separator other than ':' or '-' */
	EXPECTN ("!%M", "08\0" "00\0" "2b\0" "E5\0" "44\0" "02", 17, FAO$K_BADFLD, 2, P(mac));	/* a NUL is no separator */
	EXPECT ("!%M", "1ff-2-3-4-5-6", FAO$K_BADFLD, 2, P(mac));	/* AlphaEmu "%x-" took it as ff */
	EXPECT ("!%M", " a: b: c: d: e: f", FAO$K_BADFLD, 0, P(mac));	/* cli_routines %2x: took it */
	EXPECT ("!%M", "08:00:2b:e5:44:023", FAO$K_BADFLD, 17, P(mac));
	EXPECT ("!%M", "08:00:2b:e5:44", FAO$K_EOS, 14, P(mac));
	EXPECT ("!%6", "fe80::1", STS$K_SUCCESS, 7, P(ip6));		CHECK( (ip6[0] == 0xfe) && (ip6[15] == 1), "!%%6");
	EXPECT ("!%6", "fe80:::1", FAO$K_BADFLD, 0, P(ip6));
	EXPECT ("!%6", "::", STS$K_SUCCESS, 2, P(ip6));
	EXPECT ("!%6", "", FAO$K_EOS, 0, P(ip6));
	EXPECT ("!%6", "x", FAO$K_BADFLD, 0, P(ip6));
	EXPECT ("!%6", "1:2:3:4:5:6:7:8:9", FAO$K_BADFLD, 0, P(ip6));
	EXPECT ("!%6", "1::2:3:4:5:6:7:8", FAO$K_BADFLD, 0, P(ip6));	/* "::" must stand for a group */
	EXPECT ("!%6", "1:2:3:4:5:6:7:1.2.3.4", FAO$K_BADFLD, 0, P(ip6));
	EXPECT ("!%6", "::01.2.3.4", FAO$K_BADFLD, 0, P(ip6));
	EXPECT ("!%6", "1111:2222:3333:4444:5555:6666:7777:8888:9999:0", FAO$K_BADFLD, 0, P(ip6));	/* past 45 bytes */
	EXPECT ("[!%6]:!UW", "[::ffff:1.2.3.4]:53", STS$K_SUCCESS, 19, P(ip6), P(&w));
	CHECK( (ip6[10] == 0xff) && (ip6[11] == 0xff) && (ip6[12] == 1) && (ip6[15] == 4) && (w == 53), "mapped IPv4");
	EXPECT ("!%U", "123e4567-e89b-12d3-a456-426614174000", STS$K_SUCCESS, 36, P(uu));	CHECK( (uu[0] == 0x12) && (uu[15] == 0), "!%%U");
	EXPECT ("!%U", "123e4567-e89b-12d3-a456-42661417400", FAO$K_EOS, 35, P(uu));
	EXPECT ("!%U", "123e4567-e89b-12d3-a456_426614174000", FAO$K_BADFLD, 23, P(uu));
	EXPECT ("!%U", "123e4567:e89b-12d3-a456-426614174000", FAO$K_BADFLD, 8, P(uu));
	memset (mac, 0xEE, 6);
	EXPECT ("!%M", "08:00:2b:e5:44:0x", FAO$K_BADFLD, 16, P(mac));	CHECK( mac[0] == 0xEE, "a refused MAC writes nothing");
}

static void t_errors (void)
{
uint32_t	l;
size_t		l_pos = 777;
int		l_s;
$SCAN_PROG(l_prog, SCAN$K_MAXOPS);

	printf ("[10] control-string and parameter errors\n");
	EXPECT ("!", "x", FAO$K_BADDIR, ANY);
	EXPECT ("!5", "x", FAO$K_BADDIR, ANY);
	EXPECT ("!UX", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!UL{1,", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!UL{1,2", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!UL{,2}", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!UL{#,2}", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!UL[0]", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!UL[999]", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!UL[2", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!0UL", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!0AC", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!70000UL", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!%Q", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!%", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!2%I", "1", FAO$K_BADDIR, ANY, P(&l));
	EXPECT ("!*", "1", FAO$K_BADDIR, ANY);
	EXPECT ("!0*x", "", FAO$K_BADDIR, ANY);
	EXPECT ("!2!", "!", FAO$K_BADDIR, ANY);
	EXPECT ("!2/", "", FAO$K_BADDIR, ANY);
	EXPECT ("!~", "", FAO$K_BADDIR, ANY);				/* no case toggle in this version */
	EXPECT ("!UL.!UL", "1.2", FAO$K_NOPRM, 2, P(&l));
	EXPECT ("!AZ", "1", FAO$K_NOPRM, 0);
	EXPECT ("!AD", "1", FAO$K_NOPRM, 0, 4, P(&l));
	EXPECT ("!+x", "1", FAO$K_BADDIR, ANY);				/* !+ not at the end */

	/* The interpreter finds a bad directive only when the scan gets there; the compiler always */
	l_s = __util$scan_faol ("x!Q", "y", 1, &l_pos, NULL, 0);
	CHECK( (l_s == FAO$K_NOMATCH) && (l_pos == 0), "interpreter stops before the bad directive: %s at %zu", t_sts (l_s), l_pos);
	l_s = __util$scan_fao_compile ("abc!UL!Q", &l_prog, &l_pos);
	CHECK( (l_s == FAO$K_BADDIR) && (l_pos == 6) && (l_prog.nops == 0), "compile: BADDIR at 6, empty program: %s at %zu", t_sts (l_s), l_pos);
	l_s = __util$scan_fao_runl (&l_prog, "", 0, &l_pos, NULL, 0);
	CHECK( l_s == STS$K_SUCCESS, "an empty program matches the empty input");

	{
	char	l_ctl [SCAN$K_MAXOPS * 4 + 8], l_txt [SCAN$K_MAXOPS * 2 + 8];
	unsigned l_n = 0;

	l_ctl [0] = '\0';
	for ( int i = 0; i < SCAN$K_MAXOPS; i++ )
		strcat (l_ctl, "a!_");				/* 2 elements each */
	l_s = __util$scan_fao_compile (l_ctl, &l_prog, &l_pos);
	CHECK( (l_s == FAO$K_PRGOVF) && (l_pos == SCAN$K_MAXOPS / 2 * 3) && !l_prog.nops, "more elements than the capacity: %s at %zu", t_sts (l_s), l_pos);
	CHECK( (1 & __util$scan_fao_nops (l_ctl, &l_n, NULL)) && (l_n == 2 * SCAN$K_MAXOPS), "nops counts past SCAN$K_MAXOPS (%u)", l_n);
	for ( int i = 0; i < SCAN$K_MAXOPS; i++ )
		memcpy (l_txt + 2 * i, "a ", 2);
	l_s = __util$scan_faol (l_ctl, l_txt, 2 * SCAN$K_MAXOPS, &l_pos, NULL, 0);
	CHECK( l_s == STS$K_SUCCESS, "the interpreter has no limit of elements: %s", t_sts (l_s));
	l_ctl [SCAN$K_MAXOPS / 2 * 3] = '\0';
	CHECK( 1 & __util$scan_fao_compile (l_ctl, &l_prog, NULL), "exactly SCAN$K_MAXOPS elements compile");
	CHECK( l_prog.nops == SCAN$K_MAXOPS, "nops %u", l_prog.nops);
	}

	/* NULL arguments, a negative count: STS$K_ERROR, *a_pos not written */
	l_pos = 777;
	CHECK( __util$scan_faol (NULL, "1", 1, &l_pos, NULL, 0) == STS$K_ERROR, "NULL control string");
	CHECK( __util$scan_faol ("!UL", NULL, 1, &l_pos, NULL, 0) == STS$K_ERROR, "NULL input with a length");
	CHECK( __util$scan_faol ("!UL", "1", 1, &l_pos, NULL, 1) == STS$K_ERROR, "NULL list with a count");
	CHECK( __util$scan_faoc ("!UL", "1", 1, &l_pos, -1) == STS$K_ERROR, "negative count");
	CHECK( __util$scan_fao_compile (NULL, &l_prog, &l_pos) == STS$K_ERROR, "compile: NULL control string");
	CHECK( __util$scan_fao_compile ("x", NULL, &l_pos) == STS$K_ERROR, "compile: NULL program");
	CHECK( __util$scan_fao_runl (NULL, "1", 1, &l_pos, NULL, 0) == STS$K_ERROR, "run: NULL program");
	CHECK( __util$scan_fao_runc (&l_prog, "1", 1, &l_pos, -1) == STS$K_ERROR, "run: negative count");
	CHECK( l_pos == 777, "*a_pos not written on STS$K_ERROR (%zu)", l_pos);
	CHECK( __util$scan_faol ("x", "x", 1, NULL, NULL, 0) == STS$K_SUCCESS, "a_pos may be NULL");
	CHECK( __util$scan_faol ("", NULL, 0, &l_pos, NULL, 0) == STS$K_SUCCESS, "NULL input of length 0");
	CHECK( (__util$scan_faol ("!UL", NULL, 0, &l_pos, (fao_prm_t []) { P(&l) }, 1) == FAO$K_EOS) && (l_pos == 0), "NULL input of length 0, a field: EOS at 0");
	CHECK( (__util$scan_faol ("ab", NULL, 0, &l_pos, NULL, 0) == FAO$K_EOS) && (l_pos == 0), "NULL input of length 0, a literal: EOS at 0");
	CHECK( (1 & __util$scan_fao_compile ("!2XB[2]", &l_prog, NULL)) && (__util$scan_fao_runl (&l_prog, NULL, 0, &l_pos, (fao_prm_t []) { P(NULL) }, 1) == FAO$K_EOS),
		"compiled, NULL input of length 0: EOS");
}

static void t_lines (void)
{
uint8_t		key [32], ip [4], b;
uint32_t	l;

	printf ("[11] realistic lines\n");
	{
	uint32_t lia, ria, txq, rxq, uid; uint16_t lpn, rpn; uint8_t st; uint64_t ino;
	static const char s_tcp [] = "   0: 0100007F:0277 00000000:0000 0A 00000000:00000000 00:00000000 00000000     0        0 22897 1 0000000000000000 100 0 0 10 0";

	EXPECT ("!0_!UL:!_!8XL:!4XW!_!8XL:!4XW!_!2XB!_!8XL:!8XL!_!2XB:!8XL!_!8XL!_!UL!_!SL!_!UQ!+", s_tcp, STS$K_SUCCESS, ANY,
		P(NULL), P(&lia), P(&lpn), P(&ria), P(&rpn), P(&st), P(&txq), P(&rxq), P(NULL), P(NULL), P(NULL), P(&uid), P(NULL), P(&ino));
	CHECK( (lia == 0x0100007F) && (lpn == 0x277) && (st == 0x0A) && (ino == 22897) && (uid == 0), "/proc/net/tcp");
	}

	{
	uint16_t y; uint8_t mo, d, hh, mm, ss;

	EXPECT ("!4UW-!2UB{1,12}-!2UB{1,31} !2UB{0,23}:!2UB{0,59}:!2UB{0,60}", "2026-11-28 13:45:07", STS$K_SUCCESS, 19, P(&y), P(&mo), P(&d), P(&hh), P(&mm), P(&ss));
	CHECK( (y == 2026) && (mo == 11) && (d == 28) && (ss == 7), "date");
	EXPECT ("!4UW-!2UB{1,12}-!2UB{1,31} !2UB{0,23}:!2UB{0,59}:!2UB{0,60}", "2026-13-28 13:45:07", FAO$K_RANGE, 5, P(&y), P(&mo), P(&d), P(&hh), P(&mm), P(&ss));
	EXPECT ("!4UW-!2UB{1,12}-!2UB{1,31} !2UB{0,23}:!2UB{0,59}:!2UB{0,60}", "2026-1-28 13:45:07", FAO$K_BADFLD, 6, P(&y), P(&mo), P(&d), P(&hh), P(&mm), P(&ss));
	}

	printf ("[12] the call sites of the design\n");
	EXPECT ("signer !2XB[#]!0_!+", "signer 000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F \r", STS$K_SUCCESS, 72, 32, P(key));
	EXPECT ("signer !2XB[#]!0_!+", "signer  000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F", FAO$K_BADFLD, 7, 32, P(key));
	EXPECT ("signer !2XB[#]!0_!+", "signer 000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F0", STS$K_SUCCESS, 71, 32, P(key));	/* the caller sees '0', not '#' */
	EXPECT ("signer !2XB[#]!%#", "signer 000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F0", FAO$K_NOMATCH, 71, 32, P(key));
	EXPECT ("threshold!_!UL{#,#}!0_!/", "threshold 3\r", STS$K_SUCCESS, 12, 1, 16, P(&l));
	EXPECT ("threshold!_!UL{#,#}!0_!/", "threshold 17", FAO$K_RANGE, 10, 1, 16, P(&l));
	EXPECT ("!%I/!UB{1,32}", "192.168.1.1/24", STS$K_SUCCESS, 14, P(ip), P(&b));
	EXPECT ("!%I/!UB{1,32}", "192.168.1.1/010", STS$K_SUCCESS, 15, P(ip), P(&b));	CHECK( b == 10, "decimal, never octal");
	EXPECT ("!%I/!UB{1,32}", "192.168.1.1/99999999999", FAO$K_RANGE, 12, P(ip), P(&b));
}

static void t_macros (void)
{
uint8_t		b, mac [6];
uint16_t	w;
uint32_t	l;
uint64_t	q;
int8_t		sb;
int16_t		sw;
int32_t		sl;
int64_t		sq;
ASC		asc;
char		buf [16];
size_t		n, l_pos;
fao_desc_t	dsc = $FAO_DESC(buf);
int		l_s;
$ASCDECL(l_in, "12.345");
$SCAN_PROG(l_prog, 4);

	printf ("[13] the macros and the typed wrappers\n");
	l_s = $SCAN_FAO ("!UB{1,63}.!UW{1,1023}", "12.345", 6, &l_pos, &b, &w);
	CHECK( (l_s == STS$K_SUCCESS) && (b == 12) && (w == 345) && (l_pos == 6), "$SCAN_FAO plain");
	l_s = $SCAN_FAO ("!UB{1,63}.!UW{1,1023}", "12.345", 6, &l_pos, &b);
	CHECK( (l_s == FAO$K_NOPRM) && (l_pos == 3), "$SCAN_FAO too few: %s at %zu", t_sts (l_s), l_pos);
	l_s = $SCAN_FAO ("", "", 0, &l_pos);
	CHECK( l_s == STS$K_SUCCESS, "$SCAN_FAO no parameter");
	l_s = $SCAN_FAO_ASC ("!UB.!UW", &l_in, &l_pos, $U8(&b), $U16(&w));
	CHECK( (l_s == STS$K_SUCCESS) && (b == 12) && (w == 345), "$SCAN_FAO_ASC");

	l_s = $SCAN_FAO ("!UB !UW !UL !UQ", "1 2 3 4", 7, &l_pos, $U8(&b), $U16(&w), $U32(&l), $U64(&q));
	CHECK( (l_s == STS$K_SUCCESS) && (b == 1) && (w == 2) && (l == 3) && (q == 4), "$U8 .. $U64");
	l_s = $SCAN_FAO ("!SB !SW !SL !SQ", "-1 -2 -3 -4", 11, &l_pos, $S8(&sb), $S16(&sw), $S32(&sl), $S64(&sq));
	CHECK( (l_s == STS$K_SUCCESS) && (sb == -1) && (sw == -2) && (sl == -3) && (sq == -4), "$S8 .. $S64");
	l_s = $SCAN_FAO ("!AC !AD !AS !%M", "ab cd ef 08:00:2b:e5:44:02", 26, &l_pos, $ASCP(&asc), sizeof(buf), $CHARP(buf), $SIZEP(&n), $DSCP(&dsc), $U8(mac));
	CHECK( (l_s == STS$K_SUCCESS) && (asc.len == 2) && (n == 2) && (dsc.dsc$w_length == 2) && (mac[5] == 2), "$ASCP $CHARP $SIZEP $DSCP: %s", t_sts (l_s));
	l_s = $SCAN_FAO ("!UL", "5", 1, &l_pos, $U32(NULL));
	CHECK( l_s == STS$K_SUCCESS, "$U32(NULL)");
	l_s = $SCAN_FAO ("!UL{#,#}", "5", 1, &l_pos, 1, 9, $U32(&l));
	CHECK( (l_s == STS$K_SUCCESS) && (l == 5), "limits plain, destination typed");

	CHECK( 1 & __util$scan_fao_compile ("!UB{1,63}.!UW{1,1023}", &l_prog, NULL), "compile netid");
	l_s = $SCAN_FAO_RUN (&l_prog, "7.8", 3, &l_pos, $U8(&b), $U16(&w));
	CHECK( (l_s == STS$K_SUCCESS) && (b == 7) && (w == 8) && (l_pos == 3), "$SCAN_FAO_RUN");
	l_s = $SCAN_FAO_RUN (&l_prog, "7.0", 3, &l_pos, $U8(&b), $U16(&w));
	CHECK( (l_s == FAO$K_RANGE) && (l_pos == 2), "$SCAN_FAO_RUN RANGE at 2");
}

static void t_codes (void)
{
static const struct { const char *name; int v; } c [] = {
	{ "NEGTIM", FAO$K_NEGTIM }, { "BUFOVF", FAO$K_BUFOVF }, { "IVTIME", FAO$K_IVTIME }, { "BADDIR", FAO$K_BADDIR },
	{ "NOPRM", FAO$K_NOPRM }, { "FLDOVF", FAO$K_FLDOVF }, { "NOMATCH", FAO$K_NOMATCH }, { "BADFLD", FAO$K_BADFLD },
	{ "RANGE", FAO$K_RANGE }, { "TRAIL", FAO$K_TRAIL }, { "EOS", FAO$K_EOS }, { "TOOLONG", FAO$K_TOOLONG },
	{ "PRGOVF", FAO$K_PRGOVF } };
static const int s_new [7] = { 0x2a, 0x32, 0x3a, 0x42, 0x4a, 0x52, 0x5a };

	printf ("[14] the condition values\n");

	for ( unsigned i = 6; i < sizeof(c) / sizeof(c[0]); i++ )
		{
		CHECK( c[i].v == s_new [i - 6], "%s is 0x%x, want 0x%x", c[i].name, c[i].v, s_new [i - 6]);
		CHECK( !(1 & c[i].v), "%s must be even", c[i].name);
		CHECK( $SEV (c[i].v) == STS$K_ERROR, "%s severity %d", c[i].name, (int) $SEV (c[i].v));
		CHECK( !$FAC (c[i].v), "%s has a facility", c[i].name);
		CHECK( $MSG (c[i].v) == i - 1, "%s message number %u", c[i].name, (unsigned) $MSG (c[i].v));
		}

	for ( unsigned i = 0; i < sizeof(c) / sizeof(c[0]); i++ )
		for ( unsigned j = i + 1; j < sizeof(c) / sizeof(c[0]); j++ )
			CHECK( c[i].v != c[j].v, "%s == %s", c[i].name, c[j].name);
}

/* ------------------------------------------------------------------------------------------------------------ */
/* 1.9.1 */

static void t_skip (void)
{
uint8_t		b;
uint16_t	w;
uint32_t	l, la [4];
char		buf [8];
size_t		n;
ASC		asc;
static const char	s_hex32 [] = "0123456789abcdef0123456789ABCDEF";

	printf ("[16] the skip prefix !- : the field checked in full, no destination\n");
	EXPECT ("!-UL", "5", STS$K_SUCCESS, 1);					/* no parameter at all */
	EXPECT ("!-UL.!UL", "1.2", STS$K_SUCCESS, 3, P(&l));		CHECK( l == 2, "the parameter goes to the next field");
	EXPECT ("!-UB", "256", FAO$K_RANGE, 0);				/* the type's range */
	EXPECT ("!-UB{1,9}", "10", FAO$K_RANGE, 0);			/* the limits */
	EXPECT ("!-2UB", "1", FAO$K_EOS, 1);				/* the width */
	EXPECT ("!-2UB", "1x", FAO$K_BADFLD, 1);
	EXPECT ("!-SL", "-7", STS$K_SUCCESS, 2);
	EXPECT ("!-SB", "-129", FAO$K_RANGE, 0);
	EXPECT ("!-XQ", "10000000000000000", FAO$K_RANGE, 0);
	EXPECT ("!-UL{#,#}", "5", STS$K_SUCCESS, 1, 1, 9);		/* the limits are values: still taken */
	EXPECT ("!-UL{#,#}", "10", FAO$K_RANGE, 0, 1, 9);
	EXPECT ("!-UL{#,#}", "5", FAO$K_NOPRM, 0, 1);
	EXPECT ("!-UB{#,#}", "5", FAO$K_BADDIR, ANY, 0, 300);		/* checked as for a real field */
	EXPECT ("!-2XB[#]!UB", "0a0b7", STS$K_SUCCESS, 5, 2, P(&b));	CHECK( b == 7, "[#] count taken, no array");
	EXPECT ("!-2XB[#]", "0a0b", FAO$K_BADDIR, ANY, 0);
	EXPECT ("!-8XL[4]", s_hex32, STS$K_SUCCESS, 32);
	EXPECTN ("!-8XL[4]", s_hex32, 31, FAO$K_EOS, 31);
	EXPECT ("!-8XL[4]:!8XL[4]", "0123456789abcdef0123456789ABCDEF:00000001000000020000000300000004", STS$K_SUCCESS, 65, P(la));
	CHECK( (la[0] == 1) && (la[3] == 4), "the array after a skipped one");
	{
	char	l_long [300];

	memset (l_long, 'a', 255); l_long [255] = '\0';
	EXPECT ("!-AC", l_long, FAO$K_TOOLONG, 0);			/* the ASC capacity, without an ASC */
	}
	EXPECT ("!-AC", "ab", STS$K_SUCCESS, 2);
	EXPECT ("!-AC:!UW", "host:80", STS$K_SUCCESS, 7, P(&w));	CHECK( w == 80, "a skipped string stops at the literal");
	EXPECT ("!AC:!-UW", "host:80", STS$K_SUCCESS, 7, P(&asc));	CHECK( (asc.len == 4) && !memcmp (asc.sts, "host", 5), "a string before a skipped field");
	EXPECT ("!-AZ", "abc", FAO$K_TOOLONG, 0, 3);			/* the capacity is a value: taken */
	EXPECT ("!-AZ", "abc", STS$K_SUCCESS, 3, 4);
	EXPECT ("!-AZ", "abc", FAO$K_NOPRM, 0);
	n = 99;
	EXPECT ("!-AD=!UB", "abc=5", STS$K_SUCCESS, 5, 4, P(&b));	CHECK( (b == 5) && (n == 99), "!-AD takes the capacity only");
	EXPECT ("!-AS", "12345", STS$K_SUCCESS, 5);			/* no descriptor, no capacity */
	EXPECT ("!-4AC", "AB D", STS$K_SUCCESS, 4);
	EXPECT ("!-4AC", "AB", FAO$K_EOS, 2);
	EXPECT ("!-%I/!UB", "1.2.3.4/8", STS$K_SUCCESS, 9, P(&b));	CHECK( b == 8, "!-%%I");
	EXPECT ("!-%I", "1.2.3", FAO$K_EOS, 5);
	EXPECT ("!-%I", "01.2.3.4", FAO$K_BADFLD, 0);
	EXPECT ("!-%M", "08:00:2b:e5:44:02", STS$K_SUCCESS, 17);
	EXPECT ("!-%M", "08:00:2b:e5:44:023", FAO$K_BADFLD, 17);
	EXPECT ("[!-%6]:!UW", "[::1]:53", STS$K_SUCCESS, 8, P(&w));	CHECK( w == 53, "!-%%6");
	EXPECT ("!-%6", "fe80:::1", FAO$K_BADFLD, 0);
	EXPECT ("!-%U", "123e4567-e89b-12d3-a456-426614174000", STS$K_SUCCESS, 36);

	/* Not on what is not a field, and only right after the '!' */
	EXPECT ("!-", "", FAO$K_BADDIR, ANY);
	EXPECT ("!-!", "!", FAO$K_BADDIR, ANY);
	EXPECT ("!-*x", "x", FAO$K_BADDIR, ANY);
	EXPECT ("!-3*x", "xxx", FAO$K_BADDIR, ANY);
	EXPECT ("!-_", " ", FAO$K_BADDIR, ANY);
	EXPECT ("!-0_", "", FAO$K_BADDIR, ANY);
	EXPECT ("!-/", "", FAO$K_BADDIR, ANY);
	EXPECT ("!-+", "", FAO$K_BADDIR, ANY);
	EXPECT ("!-.", "", FAO$K_BADDIR, ANY);
	EXPECT ("!-%#", "", FAO$K_BADDIR, ANY);
	EXPECT ("!-%", "", FAO$K_BADDIR, ANY);
	EXPECT ("!--UL", "1", FAO$K_BADDIR, ANY);
	EXPECT ("!2-UL", "1", FAO$K_BADDIR, ANY);			/* the width follows the prefix: !-2UL */
	EXPECT ("!-0UL", "1", FAO$K_BADDIR, ANY);
	EXPECT ("!-UX", "1", FAO$K_BADDIR, ANY);
	EXPECT ("!3*-!UB", "---5", STS$K_SUCCESS, 4, P(&b));		/* '-' as the c of !n*c is still a character */

	/* A dry run with !- gives the status of the real one */
	EXPECT ("!-AZ", "ab", FAO$K_TOOLONG, 0, 2);
	EXPECT ("!AZ", "ab", FAO$K_TOOLONG, 0, 2, P(buf));

	/* /proc/net/tcp with the unused fields skipped: 9 parameters, not 14 */
	{
	uint32_t lia, ria, txq, rxq, uid; uint16_t lpn, rpn; uint8_t st; uint64_t ino;
	static const char s_tcp [] = "   0: 0100007F:0277 00000000:0000 0A 00000000:00000000 00:00000000 00000000     0        0 22897 1 0000000000000000 100 0 0 10 0";

	EXPECT ("!0_!-UL: !8XL:!4XW !8XL:!4XW !2XB !8XL:!8XL !-2XB:!-XQ !-8XL!_!UL!_!-SL !UQ!.!+", s_tcp, STS$K_SUCCESS, ANY,
		P(&lia), P(&lpn), P(&ria), P(&rpn), P(&st), P(&txq), P(&rxq), P(&uid), P(&ino));
	CHECK( (lia == 0x0100007F) && (lpn == 0x277) && (st == 0x0A) && (ino == 22897) && (uid == 0), "/proc/net/tcp with !-");
	}
}

static void t_bound (void)
{
uint64_t	q;
uint32_t	l;
ASC		a1, a2;

	printf ("[17] the word end !. : blanks, or a line end or the end of the input ahead\n");
	EXPECT ("!UQ!.!+", "123 abc", STS$K_SUCCESS, 4, P(&q));	CHECK( q == 123, "!. after a number");
	EXPECT ("!UQ!.!+", "123", STS$K_SUCCESS, 3, P(&q));		/* the end of the input */
	EXPECT ("!UQ!.!+", "123abc", FAO$K_NOMATCH, 3, P(&q));		/* !+ alone took it */
	EXPECT ("!UQ!+", "123abc", STS$K_SUCCESS, 3, P(&q));		/* as it was: no word end */
	EXPECT ("!UQ!.!+", "123\n", STS$K_SUCCESS, 3, P(&q));		/* a line end: left in place */
	EXPECT ("!UQ!.!+", "123\r\n", STS$K_SUCCESS, 3, P(&q));
	EXPECT ("!UQ!.!+", "123 \t x", STS$K_SUCCESS, 6, P(&q));	/* every blank taken */
	EXPECT ("!UQ!_!+", "123", FAO$K_EOS, 3, P(&q));		/* the case !. is for: !_ wants a blank */
	EXPECT ("!UQ!.", "123  ", STS$K_SUCCESS, 5, P(&q));
	EXPECT ("!UQ!.", "123\n", FAO$K_TRAIL, 3, P(&q));		/* the line end is not taken ... */
	EXPECT ("!UQ!.!/", "123\n", STS$K_SUCCESS, 4, P(&q));		/* ... !/ takes it */
	EXPECT ("!UQ!.!/", "123 \r\n", STS$K_SUCCESS, 6, P(&q));
	EXPECT ("!UQ!.!/", "123", STS$K_SUCCESS, 3, P(&q));
	EXPECT ("!UQ!.!%#", "123 # c", STS$K_SUCCESS, 7, P(&q));
	EXPECT ("!UQ!.!%#", "123# c", FAO$K_NOMATCH, 3, P(&q));	/* '#' is not a word end */
	EXPECT ("!UL!.!UL", "1 2", STS$K_SUCCESS, 3, P(&l), P(&l));
	EXPECT ("!UL!.!UL", "1\n2", FAO$K_BADFLD, 1, P(&l), P(&l));
	EXPECTN ("!UL!.", "5\0", 2, FAO$K_NOMATCH, 1, P(&l));		/* a NUL is not a word end */
	EXPECT ("!UL!.", "5\rx", FAO$K_TRAIL, 1, P(&l));		/* a CR is left for !/ to judge */
	EXPECT ("!.", "", STS$K_SUCCESS, 0);
	EXPECT ("!.", "x", FAO$K_NOMATCH, 0);
	EXPECT ("!.!.", "  ", STS$K_SUCCESS, 2);
	EXPECT ("!AC!.!AC", "ab cd", STS$K_SUCCESS, 5, P(&a1), P(&a2));	CHECK( (a1.len == 2) && (a2.len == 2), "!AC!.!AC");
	EXPECT ("!AC!.", "ab", STS$K_SUCCESS, 2, P(&a1));
	/* The table of the reference manual, 3.3.6 */
	EXPECT ("!UQ!_!+", "123 abc", STS$K_SUCCESS, 4, P(&q));
	EXPECT ("!UQ!_!+", "123\n", FAO$K_NOMATCH, 3, P(&q));
	EXPECT ("!UQ!_!+", "123abc", FAO$K_NOMATCH, 3, P(&q));
	EXPECT ("!UQ!.!/", "123 abc", FAO$K_NOMATCH, 4, P(&q));
	EXPECT ("!UQ!.!/", "123abc", FAO$K_NOMATCH, 3, P(&q));
	EXPECT ("!UQ!+", "123\n", STS$K_SUCCESS, 3, P(&q));
	EXPECT ("!2.", "", FAO$K_BADDIR, ANY);
	EXPECT ("!0.", "", FAO$K_BADDIR, ANY);
	EXPECT ("a.b", "a.b", STS$K_SUCCESS, 3);			/* a '.' of the text is still a literal */
	EXPECT ("!UB.!UB", "1.2", STS$K_SUCCESS, 3, P(&a1), P(&a1));
}

$SCAN_PROG_STATIC(s_fileprog, 3);			/* file scope, static (the macro is a declaration) */
$SCAN_PROG(g_extprog, 2);					/* file scope, external */

static void t_prog (void)
{
$SCAN_PROG_STATIC(l_sprog, 2);
SCAN$OP		l_own [5];
SCAN$PROGHDR	l_init = $SCAN_PROG_INIT(l_own), l_zero = { 0, 0, NULL }, l_bad = { 0, 5, NULL };
size_t		l_pos;
unsigned	l_n;
uint8_t		b;
uint16_t	w;
int		l_s;
$SCAN_PROG(l_prog, 2);

	printf ("[18] the program in the caller's storage\n");
	printf ("    sizeof(SCAN$OP) %zu, sizeof(SCAN$PROGHDR) %zu\n", sizeof(SCAN$OP), sizeof(SCAN$PROGHDR));
	CHECK( sizeof(SCAN$OP) == 24, "SCAN$OP is %zu bytes", sizeof(SCAN$OP));
	CHECK( sizeof(SCAN$PROGHDR) <= 16, "SCAN$PROGHDR is %zu bytes", sizeof(SCAN$PROGHDR));
	CHECK( (l_prog.cap == 2) && (l_sprog.cap == 2) && (s_fileprog.cap == 3) && (g_extprog.cap == 2) && (l_init.cap == 5), "the capacities");

	/* The count of elements */
	CHECK( (1 & __util$scan_fao_nops ("a!_b", &l_n, NULL)) && (l_n == 3), "nops a!_b = 3 (%u)", l_n);
	CHECK( (1 & __util$scan_fao_nops ("", &l_n, NULL)) && (l_n == 0), "nops of \"\" = 0");
	CHECK( (1 & __util$scan_fao_nops ("!UB{1,63}.!UW{1,1023}", &l_n, NULL)) && (l_n == 3), "nops netid = 3 (%u)", l_n);
	l_pos = 0;
	CHECK( (__util$scan_fao_nops ("x!Q", &l_n, &l_pos) == FAO$K_BADDIR) && (l_pos == 1), "nops: BADDIR at 1 (%zu)", l_pos);
	CHECK( (__util$scan_fao_nops ("!+x", &l_n, &l_pos) == FAO$K_BADDIR) && (l_pos == 0), "nops: !+ not at the end");
	CHECK( __util$scan_fao_nops (NULL, &l_n, NULL) == STS$K_ERROR, "nops: NULL control string");
	CHECK( __util$scan_fao_nops ("x", NULL, NULL) == STS$K_ERROR, "nops: NULL count");

	/* Exactly the capacity, one more */
	CHECK( (1 & __util$scan_fao_compile ("a!_", &l_prog, NULL)) && (l_prog.nops == 2), "2 elements into 2");
	l_pos = 0;
	l_s = __util$scan_fao_compile ("a!_b", &l_prog, &l_pos);
	CHECK( (l_s == FAO$K_PRGOVF) && (l_pos == 3) && !l_prog.nops, "3 elements into 2: %s at %zu, nops %u", t_sts (l_s), l_pos, l_prog.nops);
	CHECK( __util$scan_fao_runl (&l_prog, "", 0, &l_pos, NULL, 0) == STS$K_SUCCESS, "the program left empty");
	l_s = __util$scan_fao_compile ("a!Qb", &l_prog, &l_pos);
	CHECK( (l_s == FAO$K_BADDIR) && (l_pos == 1), "a bad directive within the capacity: BADDIR at 1");
	l_s = __util$scan_fao_compile ("a!_b!Q", &l_prog, &l_pos);
	CHECK( (l_s == FAO$K_PRGOVF) && (l_pos == 3), "the program is full before the bad directive: PRGOVF at 3");

	/* Every declaration form runs */
	CHECK( 1 & __util$scan_fao_compile ("!UB{1,63}.!UW{1,1023}", &s_fileprog, NULL), "file-scope static");
	CHECK( (1 & $SCAN_FAO_RUN (&s_fileprog, "7.8", 3, &l_pos, $U8(&b), $U16(&w))) && (b == 7) && (w == 8), "run file-scope static");
	CHECK( 1 & __util$scan_fao_compile ("!UB!_", &g_extprog, NULL), "file-scope external");
	CHECK( (1 & $SCAN_FAO_RUN (&g_extprog, "9 ", 2, &l_pos, $U8(&b))) && (b == 9), "run file-scope external");
	CHECK( 1 & __util$scan_fao_compile ("!-1UB!UB", &l_sprog, NULL), "function static");
	CHECK( (1 & $SCAN_FAO_RUN (&l_sprog, "123", 3, &l_pos, $U8(&b))) && (b == 23), "run function static (!-1UB!UB on 123)");
	CHECK( 1 & __util$scan_fao_compile ("!UB{1,63}.!UW{1,1023}!.", &l_init, NULL), "$SCAN_PROG_INIT");
	CHECK( (1 & $SCAN_FAO_RUN (&l_init, "1.2 ", 4, &l_pos, $U8(&b), $U16(&w))) && (b == 1) && (w == 2), "run $SCAN_PROG_INIT");

	/* A header without an array */
	l_s = __util$scan_fao_compile ("x", &l_zero, &l_pos);
	CHECK( (l_s == FAO$K_PRGOVF) && (l_pos == 0), "a zeroed SCAN$PROGHDR: PRGOVF at 0 (%s)", t_sts (l_s));
	CHECK( __util$scan_fao_compile ("", &l_zero, &l_pos) == STS$K_SUCCESS, "a zeroed SCAN$PROGHDR holds the empty control string");
	CHECK( __util$scan_fao_runl (&l_zero, "", 0, &l_pos, NULL, 0) == STS$K_SUCCESS, "and runs it");
	CHECK( __util$scan_fao_compile ("x", &l_bad, &l_pos) == STS$K_ERROR, "a capacity without an array: ERROR");

	/* A program inside a structure: the forms of the reference manual, 3.3.11 */
	{
	typedef struct parser_t
	{
		SCAN$OP		ops [3];
		SCAN$PROGHDR	prog;
	} PARSER;

	static	PARSER	s_parser = { .prog = $SCAN_PROG_INIT(s_parser.ops) };
	PARSER		l_parser;

	l_parser.prog = (SCAN$PROGHDR) $SCAN_PROG_INIT(l_parser.ops);
	CHECK( (s_parser.prog.cap == 3) && (s_parser.prog.ops == s_parser.ops) && (l_parser.prog.cap == 3) && (l_parser.prog.ops == l_parser.ops),
		"a SCAN$PROGHDR in a structure, static and automatic");
	CHECK( (1 & __util$scan_fao_compile ("!UB{1,63}.!UW{1,1023}", &s_parser.prog, NULL)) && (1 & __util$scan_fao_compile ("!UB!.", &l_parser.prog, NULL)),
		"compile into them");
	CHECK( (1 & $SCAN_FAO_RUN (&s_parser.prog, "5.6", 3, &l_pos, $U8(&b), $U16(&w))) && (b == 5) && (w == 6), "run the static one");
	CHECK( (1 & $SCAN_FAO_RUN (&l_parser.prog, "4 ", 2, &l_pos, $U8(&b))) && (b == 4), "run the automatic one");
	}

	/* Past the 16 bits of cap: 65536 elements are PRGOVF for the count and for a full program alike */
	{
	char		*l_big = malloc (3 * 32768 + 1);
	SCAN$OP		*l_ops = malloc (SCAN$K_MAXCAP * sizeof(SCAN$OP));
	SCAN$PROGHDR	l_hdr = { 0, SCAN$K_MAXCAP, l_ops };

	for ( int i = 0; i < 32768; i++ )
		memcpy (l_big + 3 * i, "a!_", 3);
	l_big [3 * 32768] = '\0';
	l_pos = 0;
	l_s = __util$scan_fao_nops (l_big, &l_n, &l_pos);
	CHECK( (l_s == FAO$K_PRGOVF) && (l_pos == 3 * 32767 + 1), "nops: 65536 elements: %s at %zu", t_sts (l_s), l_pos);
	l_pos = 0;
	l_s = __util$scan_fao_compile (l_big, &l_hdr, &l_pos);
	CHECK( (l_s == FAO$K_PRGOVF) && (l_pos == 3 * 32767 + 1) && !l_hdr.nops, "compile: 65536 elements into 65535: %s at %zu", t_sts (l_s), l_pos);
	l_big [3 * 32767 + 1] = '\0';				/* 65535 elements */
	CHECK( (1 & __util$scan_fao_nops (l_big, &l_n, NULL)) && (l_n == SCAN$K_MAXCAP), "nops: 65535 elements (%u)", l_n);
	CHECK( (1 & __util$scan_fao_compile (l_big, &l_hdr, NULL)) && (l_hdr.nops == SCAN$K_MAXCAP), "compile: 65535 elements fit");
	free (l_ops);
	free (l_big);
	}

	/* A damaged header is refused by the run */
	l_prog.nops = 3;
	CHECK( __util$scan_fao_runl (&l_prog, "", 0, &l_pos, NULL, 0) == STS$K_ERROR, "run: nops past cap");
	l_bad.nops = 1;
	CHECK( __util$scan_fao_runl (&l_bad, "", 0, &l_pos, NULL, 0) == STS$K_ERROR, "run: no array");
}

#ifndef	_WIN32
/* One compiled program, read by several threads at once (run it under TSan to see that nothing is written) */
$SCAN_PROG_STATIC(g_prog, 8);

static void *t_thread (void *a_arg)
{
char		l_txt [32];
uint8_t		l_a;
uint16_t	l_n;
size_t		l_pos;
uintptr_t	l_bad = 0;

	for ( unsigned i = 0; i < 20000; i++ )
		{
		unsigned l_x = (unsigned) ((uintptr_t) a_arg * 7 + i) % 63 + 1, l_y = i % 1023 + 1;
		int	l_len = snprintf (l_txt, sizeof(l_txt), "AREA %u.%u", l_x, l_y);

		if ( !(1 & $SCAN_FAO_RUN (&g_prog, l_txt, (size_t) l_len, &l_pos, $U8(&l_a), $U16(&l_n))) || (l_a != l_x) || (l_n != l_y) )
			l_bad++;
		}

	return	(void *) l_bad;
}

static void t_threads (void)
{
pthread_t	l_t [4];
void		*l_rc;
uintptr_t	l_bad = 0;

	printf ("[15] a compiled program shared by threads\n");
	CHECK( 1 & __util$scan_fao_compile ("area !UB{1,63}.!UW{1,1023}", &g_prog, NULL), "compile");

	for ( uintptr_t i = 0; i < 4; i++ )
		pthread_create (&l_t [i], NULL, t_thread, (void *) i);

	for ( int i = 0; i < 4; i++ )
		{
		pthread_join (l_t [i], &l_rc);
		l_bad += (uintptr_t) l_rc;
		}

	CHECK( !l_bad, "%u wrong results from the threads", (unsigned) l_bad);
}
#endif

int	main (void)
{
	t_numbers ();
	t_text ();
	t_strings ();
	t_addresses ();
#ifndef	_WIN32
	t_ip6_pton ();
#endif
	t_errors ();
	t_lines ();
	t_macros ();
	t_codes ();
	t_skip ();
	t_bound ();
	t_prog ();
#ifndef	_WIN32
	t_threads ();
#endif

	TEST_DONE();
}

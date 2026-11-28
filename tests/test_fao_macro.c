/*
**++
**
**  FACILITY:  starlet - regression tests
**
**  ABSTRACT:	The $FAO() macro and __util$faoc(): the parameters written plain give the same text
**	as __util$fao with casts; none, one and sixteen parameters; a control string that wants more
**	than were given gets 0 and FAO$K_NOPRM; a pointer, a quadword, a negative longword, a time.
**	starlet.h is deliberately the FIRST include: it must work without any help.
**
**  MODULE:  test_fao_macro.c
**
**  AUTHORS: RRL
**
**  CREATION DATE:  22-NOV-2026
**
**--
*/

#define __MODULE__ "TST$"

#include "starlet.h"

#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "test_harness.h"

/*
**  TheWorks 48-92.  A 32-bit build (armhf, i386) of this test fails to compile if a pointer passed to
**  $FAO() is cast straight to the 64-bit fao_prm_t again.  On a 64-bit target that cast gives the
**  same value as the right one, so the checks below look at the choice FAO$_SEL() makes, at compile
**  time: uintptr_t for a pointer, an array, a string literal, a function; the type itself otherwise.
*/
#if	defined(__GNUC__) && !defined(__cplusplus)
#pragma	GCC diagnostic error "-Wpointer-to-int-cast"
#pragma	GCC diagnostic error "-Wint-to-pointer-cast"

#define	SEL$IS(x, t)	__builtin_types_compatible_p(__typeof__(FAO$_SEL(x)), t)

/* Only declared, never defined: they appear only where nothing is evaluated (__typeof__), so nothing
** is linked - and clang's -Wunneeded-internal-declaration has no static to complain about */
typedef	enum { SEL$K_NEG = -1 } SEL$ENUM;
extern	const char	*s_selp;
extern	char		s_selarr [4];
extern	struct sel_bf_t { int s:3; long long q:40; } s_selbf;
extern	SEL$ENUM	s_selen;
extern	char		s_selch;
extern	int64_t		s_selq;
extern	double		s_seld;
extern	int		s_self (void);

_Static_assert( SEL$IS(s_selp, uintptr_t), "a pointer goes through uintptr_t");
_Static_assert( SEL$IS(s_selarr, uintptr_t), "an array goes through uintptr_t");
_Static_assert( SEL$IS("literal", uintptr_t), "a string literal goes through uintptr_t");
_Static_assert( SEL$IS(s_self, uintptr_t), "a function goes through uintptr_t");
_Static_assert( SEL$IS(&s_selq, uintptr_t), "an address goes through uintptr_t");
_Static_assert( SEL$IS(0, int) && SEL$IS(-1, int), "an int stays an int");
_Static_assert( SEL$IS(s_selch, char), "a char stays a char");
_Static_assert( SEL$IS(s_selen, __typeof__(s_selen)), "an enum stays an enum");
_Static_assert( SEL$IS(s_selq, int64_t), "a quadword stays a quadword");
_Static_assert( SEL$IS(s_seld, double), "a double stays a double");
/* __typeof__ refuses a bit-field: +0 gives its arithmetic type, never uintptr_t if (x) was chosen */
_Static_assert( __builtin_types_compatible_p(__typeof__(FAO$_SEL(s_selbf.s) + 0), int), "a bit-field is not a pointer");
_Static_assert( !__builtin_types_compatible_p(__typeof__(FAO$_SEL(s_selbf.q) + 0), __typeof__((uintptr_t) 0 + 0)),
	"a quadword bit-field is not a pointer");
#endif

static char		g_buf [512];
static unsigned short	g_len;

#define	SAME(want)	( (g_len == strlen(want)) && !memcmp(g_buf, want, g_len) )

int	main (void)
{
fao_desc_t	l_dsc = $FAO_DESC(g_buf);
char		l_ref [512];
fao_desc_t	l_rdsc = $FAO_DESC(l_ref);
unsigned short	l_rlen = 0;
unsigned char	l_ip [4] = { 192, 168, 1, 10 };
int		l_sts;
uint32_t	l_u32 = 4000000000U;
int32_t		l_neg = -42;
int64_t		l_q = -5000000000LL;

	/* The example of the manual */
	l_sts = $FAO("!AZ has !UL file!%S", &g_len, &l_dsc, "BACKUP", 3);
	CHECK( (l_sts == STS$K_SUCCESS) && SAME("BACKUP has 3 files"), "plain parameters: %.*s", g_len, g_buf);

	/* No parameter at all */
	l_sts = $FAO("no directives!/", &g_len, &l_dsc);
	CHECK( (l_sts == STS$K_SUCCESS) && SAME("no directives\r\n"), "no parameters: %.*s", g_len, g_buf);

	/* The same text as __util$fao with the casts written by hand */
	l_sts = $FAO("peer !%I got !UL file!%S, mask !XL", &g_len, &l_dsc, l_ip, 2, 0xFF00);
	__util$fao("peer !%I got !UL file!%S, mask !XL", &l_rlen, &l_rdsc, (fao_prm_t)(uintptr_t) l_ip, (fao_prm_t) 2, (fao_prm_t) 0xFF00);
	CHECK( (l_sts == STS$K_SUCCESS) && (g_len == l_rlen) && !memcmp(g_buf, l_ref, g_len), "as __util$fao: %.*s", g_len, g_buf);
	CHECK( SAME("peer 192.168.1.10 got 2 files, mask 0000FF00"), "address directive: %.*s", g_len, g_buf);

	/* Widths: an unsigned longword above 2^31, a negative longword, a negative quadword */
	l_sts = $FAO("!UL !SL !SQ", &g_len, &l_dsc, l_u32, l_neg, l_q);
	CHECK( (l_sts == STS$K_SUCCESS) && SAME("4000000000 -42 -5000000000"), "widths: %.*s", g_len, g_buf);

	/* Sixteen parameters - the most FAO$_EACH takes */
	l_sts = $FAO("!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL", &g_len, &l_dsc, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 1, 2, 3, 4, 5, 6);
	CHECK( (l_sts == STS$K_SUCCESS) && SAME("1234567890123456"), "sixteen: %.*s", g_len, g_buf);

	/* Fewer parameters than the control string wants: 0 and FAO$K_NOPRM, nothing read past the list */
	l_sts = $FAO("!UL and !UL", &g_len, &l_dsc, 7);
	CHECK( (l_sts == FAO$K_NOPRM) && SAME("7 and 0"), "too few: sts=%d %.*s", l_sts, g_len, g_buf);

	/*
	** TheWorks 48-92: the values through FAO$_C().  A negative narrow integer stays sign-extended to
	** 64 bits, a 64-bit one is not truncated, a pointer arrives as its address, an array or a bit-field
	** as its value.  On a 64-bit target a wrong choice of FAO$_SEL() gives the same values: the
	** compile-time checks above are the ones that tell.
	*/
	{
	signed char	l_sc = -1;
	short		l_sh = -2;
	long		l_lg = -3;
	struct { int s:3; long long q:40; unsigned u:4; } l_bf = { -1, -3, 9 };
	enum { L_NEG = -7 } l_en = L_NEG;
	const char	*l_p = "abc";
	char		l_arr [] = "xyz";
	unsigned char	l_cstr [] = { 2, 'h', 'i' };
	fao_desc_t	l_sdsc = { 3, 0, 0, "def" };
	char		l_want [64];
	int		l_wlen;

	l_sts = $FAO("!XQ !XQ !XQ !XQ !SQ", &g_len, &l_dsc, -1, l_sc, l_sh, l_lg, l_en);
	CHECK( (l_sts == STS$K_SUCCESS) && SAME("FFFFFFFFFFFFFFFF FFFFFFFFFFFFFFFF FFFFFFFFFFFFFFFE FFFFFFFFFFFFFFFD -7"),
		"negative narrow integers sign-extended: %.*s", g_len, g_buf);

	l_sts = $FAO("!SQ !UQ !XQ !UQ", &g_len, &l_dsc, INT64_MIN, UINT64_MAX, 0x123456789ABCDEF0ULL, 1ULL << 40);
	CHECK( (l_sts == STS$K_SUCCESS) && SAME("-9223372036854775808 18446744073709551615 123456789ABCDEF0 1099511627776"),
		"64-bit values not truncated: %.*s", g_len, g_buf);

	l_sts = $FAO("!SL !SQ !UL", &g_len, &l_dsc, l_bf.s, l_bf.q, l_bf.u);
	CHECK( (l_sts == STS$K_SUCCESS) && SAME("-1 -3 9"), "bit-fields: %.*s", g_len, g_buf);

	l_sts = $FAO("!AZ/!AZ/!AC/!AS/!AD", &g_len, &l_dsc, l_p, l_arr, l_cstr, &l_sdsc, 2, l_p + 1);
	CHECK( (l_sts == STS$K_SUCCESS) && SAME("abc/xyz/hi/def/bc"), "pointers to the string directives: %.*s", g_len, g_buf);

	l_sts = $FAO("!XQ", &g_len, &l_dsc, l_p);
	l_wlen = snprintf(l_want, sizeof(l_want), "%016llX", (unsigned long long) (uintptr_t) l_p);
	CHECK( (l_sts == STS$K_SUCCESS) && (g_len == l_wlen) && !memcmp(g_buf, l_want, g_len),
		"a pointer is its address, zero-extended: %.*s, want %s", g_len, g_buf, l_want);
	}

	/* __util$faoc refuses a negative count */
	CHECK( __util$faoc("x", &g_len, &l_dsc, -1) == STS$K_ERROR, "negative count");

	TEST_DONE();
}

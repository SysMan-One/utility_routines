/*
**++
**
**  FACILITY:  starlet - regression tests
**
**  ABSTRACT:	A compile-time test of the typed destination wrappers of $SCAN_FAO ($U8 ... $DSCP), run by
**	cmake/check_compile_fail.cmake (ctest scan_fao_types): as it stands it must compile; with
**	-DSCAN_WRONG_TYPE and one -DSCAN_KIND_<kind> it passes one wrong pointer type and must NOT compile.
**	It is never linked or run.  Since 1.9.1 also the program declarations: the 1.9.0 form (SCAN$PROG,
**	struct scan_prog_t) and a capacity outside 1..65535 must not compile, the 1.9.1 forms must.  A pointer of the same width and the other signedness (int16_t * for
**	$U16, uint8_t * for $CHARP) is only a -Wpointer-sign warning, not an error: it stores the right
**	number of bytes, so the wrong cases here are all of another width or another kind.
**
**  MODULE:  test_scan_fao_types.c
**
**  AUTHORS: RRL
**
**  CREATION DATE:  28-NOV-2026
**
**--
*/

#define __MODULE__ "TST$"

#include "starlet.h"

int	t_types (const char *a_src, size_t a_len);

int	t_types (const char *a_src, size_t a_len)
{
uint8_t		l_u8, l_mac [6];
uint16_t	l_u16;
uint32_t	l_u32;
uint64_t	l_u64;
int8_t		l_s8;
int16_t		l_s16;
int32_t		l_s32;
int64_t		l_s64;
ASC		l_asc;
char		l_buf [16];
size_t		l_n, l_pos;
fao_desc_t	l_dsc = $FAO_DESC(l_buf);
int		l_sts = 0;

#ifndef	SCAN_WRONG_TYPE
	l_sts |= $SCAN_FAO("!UB!UW!UL!UQ", a_src, a_len, &l_pos, $U8(&l_u8), $U16(&l_u16), $U32(&l_u32), $U64(&l_u64));
	l_sts |= $SCAN_FAO("!SB!SW!SL!SQ", a_src, a_len, &l_pos, $S8(&l_s8), $S16(&l_s16), $S32(&l_s32), $S64(&l_s64));
	l_sts |= $SCAN_FAO("!AC !AD !AS !%M", a_src, a_len, &l_pos, $ASCP(&l_asc), sizeof(l_buf), $CHARP(l_buf), $SIZEP(&l_n), $DSCP(&l_dsc), $U8(l_mac));
	l_sts |= $SCAN_FAO("!UL", a_src, a_len, &l_pos, $U32(NULL));
	l_sts |= $SCAN_FAO("!-UL!_!-8XL[4]!_!UB{#,#}!_!-AZ", a_src, a_len, &l_pos, 1, 9, $U8(&l_u8), sizeof(l_buf));	/* 1.9.1: !- takes no destination */
	{
	$SCAN_PROG(l_prog, 4);
	$SCAN_PROG_STATIC(l_sprog, SCAN$K_MAXCAP);		/* the largest capacity compiles */
	static	struct { SCAN$OP ops [2]; SCAN$PROGHDR prog; } s_in = { .prog = $SCAN_PROG_INIT(s_in.ops) };
	struct { SCAN$OP ops [2]; SCAN$PROGHDR prog; } l_in;

	l_in.prog = (SCAN$PROGHDR) $SCAN_PROG_INIT(l_in.ops);
	l_sts |= __util$scan_fao_compile("!UL", &l_sprog, &l_pos) | __util$scan_fao_compile("!UL", &s_in.prog, &l_pos)
		| __util$scan_fao_compile("!UL", &l_in.prog, &l_pos);

	l_sts |= __util$scan_fao_compile("!-UL!.!UW", &l_prog, &l_pos);
	l_sts |= $SCAN_FAO_RUN(&l_prog, a_src, a_len, &l_pos, $U16(&l_u16));
	}
#else
#if	defined(SCAN_KIND_U8)
	l_sts |= $SCAN_FAO("!UB", a_src, a_len, &l_pos, $U8(&l_u16));
#elif	defined(SCAN_KIND_U16)
	l_sts |= $SCAN_FAO("!UW", a_src, a_len, &l_pos, $U16(&l_u32));
#elif	defined(SCAN_KIND_U32)
	l_sts |= $SCAN_FAO("!UL", a_src, a_len, &l_pos, $U32(&l_n));		/* size_t *: refused on LP64 only (ILP32: the same type) */
	l_sts |= $SCAN_FAO("!UL", a_src, a_len, &l_pos, $U32(&l_u64));
#elif	defined(SCAN_KIND_U64)
	l_sts |= $SCAN_FAO("!UQ", a_src, a_len, &l_pos, $U64(&l_u32));
#elif	defined(SCAN_KIND_S8)
	l_sts |= $SCAN_FAO("!SB", a_src, a_len, &l_pos, $S8(&l_s16));
#elif	defined(SCAN_KIND_S16)
	l_sts |= $SCAN_FAO("!SW", a_src, a_len, &l_pos, $S16(&l_s32));
#elif	defined(SCAN_KIND_S32)
	l_sts |= $SCAN_FAO("!SL", a_src, a_len, &l_pos, $S32(&l_s64));
#elif	defined(SCAN_KIND_S64)
	l_sts |= $SCAN_FAO("!SQ", a_src, a_len, &l_pos, $S64(&l_s32));
#elif	defined(SCAN_KIND_ASCP)
	l_sts |= $SCAN_FAO("!AC", a_src, a_len, &l_pos, $ASCP(l_buf));
#elif	defined(SCAN_KIND_CHARP)
	l_sts |= $SCAN_FAO("!AZ", a_src, a_len, &l_pos, sizeof(l_buf), $CHARP(&l_u32));
#elif	defined(SCAN_KIND_SIZEP)
	l_sts |= $SCAN_FAO("!AD", a_src, a_len, &l_pos, sizeof(l_buf), $CHARP(l_buf), $SIZEP(&l_u16));	/* size_t is never 16 bits wide */
#elif	defined(SCAN_KIND_DSCP)
	l_sts |= $SCAN_FAO("!AS", a_src, a_len, &l_pos, $DSCP(&l_asc));
#elif	defined(SCAN_KIND_PROG190)
	SCAN$PROG	l_prog;					/* the 1.9.0 form: must not compile against 1.9.1 */

	l_sts |= __util$scan_fao_compile("!UL", &l_prog, &l_pos);
#elif	defined(SCAN_KIND_PROGTAG)
	struct scan_prog_t	l_prog;				/* the 1.9.0 structure tag: gone too */

	l_sts |= __util$scan_fao_compile("!UL", (void *) &l_prog, &l_pos);
#elif	defined(SCAN_KIND_CAPBIG)
	$SCAN_PROG(l_prog, 70000);				/* cap is 16 bits: would be 4464 */

	l_sts |= __util$scan_fao_compile("!UL", &l_prog, &l_pos);
#elif	defined(SCAN_KIND_CAP0)
	$SCAN_PROG_STATIC(l_prog, 0);

	l_sts |= __util$scan_fao_compile("!UL", &l_prog, &l_pos);
#elif	defined(SCAN_KIND_INITBIG)
	static SCAN$OP	l_ops [70000];
	SCAN$PROGHDR	l_prog = $SCAN_PROG_INIT(l_ops);	/* an own array past 65535: refused as well */

	l_sts |= __util$scan_fao_compile("!UL", &l_prog, &l_pos);
#endif
#endif
	(void) l_mac; (void) l_dsc; (void) l_n; (void) l_asc;

	return	l_sts;
}

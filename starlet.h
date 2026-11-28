/*
**++
**
**  FACILITY:	STARLET - Portable analogues of OpenVMS system services
**
**  MODULE:	starlet.h
**
**  ABSTRACT:	Public definitions and prototypes of portable analogues of OpenVMS
**		system services: $FAO/$FAOL, $BINTIM, $GETTIM, $ASCTIM, $ADD_TIMES,
**		$SUB_TIMES (as __util$...), their completion codes and types; $SCAN_FAO,
**		the strict scanner with FAO-style directives (scanfao.c).
**
**  AUTHOR:	StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)
**
**  CREATION DATE:  24-JUL-2026
**
**  IDENT:	X.01-06		REV: 1.6.0
**
**  MODIFICATION HISTORY:
**
**	X.01-06		28-NOV-2026	RRL
**		StarLet 1.9.0: $SCAN_FAO - the parsing counterpart of $FAO (scanfao.c): __util$scan_faol/c,
**		__util$scan_fao_compile, __util$scan_fao_runl/c, SCAN$PROG, the macros $SCAN_FAO,
**		$SCAN_FAO_ASC, $SCAN_FAO_RUN, the typed destinations $U8 ... $S64, $ASCP, $CHARP, $SIZEP,
**		$DSCP; FAO$K_NOMATCH, BADFLD, RANGE, TRAIL, EOS, TOOLONG (0x2a .. 0x52).
**
**	X.01-05		22-NOV-2026	RRL
**		StarLet 1.8.0: $FAO() - __util$fao with the parameters written plain, cast and counted
**		by FAO$_NARG/FAO$_EACH as $PUTMSG_FAO and $LOG_FAO do; __util$faoc(), the counted
**		varargs form it calls (a directive past the last parameter gets 0 and FAO$K_NOPRM).
**
**	X.01-04		31-OCT-2026	CLD
**		StarLet 1.7.0: includes utility_routines.h itself (include order no longer matters);
**		FAO$K_* are real condition values (BADDIR 6 -> 0x12; NOPRM, FLDOVF added).
**
**	X.01-03		24-JUL-2026	CLAUDE
**		Prototypes of UTIL$GETTIM, UTIL$ASCTIM, UTIL$ADD_TIMES,
**		UTIL$SUB_TIMES added; FAO$K_NEGTIM added.
**
**	X.01-02		24-JUL-2026	CLAUDE
**		Module renamed fao.h -> starlet.h (facility STARLET).
**		No functional changes.
**
**	X.01-01		24-JUL-2026	CLAUDE
**		Routine prefix changed sys$ -> util$; fao_time_t moved
**		here from fao.c; UTIL$BINTIM added; FAO$K_IVTIME added.
**
**	X.01-00		24-JUL-2026	CLAUDE
**		Initial version.
**
**--
*/

#ifndef	__STARLET$H__
#define	__STARLET$H__	1

#include	<stddef.h>
#include	<stdint.h>

#ifdef	__cplusplus
extern "C" {
#endif

/*
**  STS$K_* are enumerators of utility_routines.h: pulled in here, so the
**  include order of the two headers does not matter.
*/
#include	"utility_routines.h"

/*
**  FAO and binary-time completion codes: OpenVMS-layout condition values
**  (severity in bits 0-2, message number in bits 3-15, no facility), all
**  even, so only STS$K_SUCCESS (1) is a success.  Numbers are stable from
**  1.7.0 on, except FAO$K_BADDIR (was 6).
*/
#define	FAO$K_BUFOVF	0x0a	/* Output buffer overflow, result truncated */
#define	FAO$K_BADDIR	0x12	/* Unknown, malformed or truncated directive */
#define	FAO$K_IVTIME	0x0c	/* Invalid time string (UTIL$BINTIM)	*/
#define	FAO$K_NEGTIM	0x08	/* Negative time result (LIB$_NEGTIM)	*/
#define	FAO$K_NOPRM	0x1a	/* Too few parameters for the control string */
#define	FAO$K_FLDBUF	512	/* The longest !n<...!> field text			*/
#define	FAO$K_FLDOVF	0x22	/* !n<...!> field text longer than FAO$K_FLDBUF, cut */

/*
**  Completion codes of $SCAN_FAO (1.9.0): message numbers 5..10, severity ERROR.  FAO$K_BADDIR (a
**  bad control string) and FAO$K_NOPRM (too few parameters) are shared with $FAO.
*/
#define	FAO$K_NOMATCH	0x2a	/* A literal, a blank or a line end of the control string is not in the input	*/
#define	FAO$K_BADFLD	0x32	/* Malformed field: no digit, wrong digit count, bad address, empty string	*/
#define	FAO$K_RANGE	0x3a	/* A number does not fit its type or its {lo,hi} limits				*/
#define	FAO$K_TRAIL	0x42	/* The control string ended, the input did not (no !+ at the end)		*/
#define	FAO$K_EOS	0x4a	/* The input ended, the control string did not					*/
#define	FAO$K_TOOLONG	0x52	/* A string field is longer than its destination				*/

/*
**  Limits
*/
#define	FAO$K_MAXPRM	64	/* Max number of cached parameters ($FAO)   */
#define	FAO$K_MAXDEPTH	4	/* Max nesting depth of !n( ) / !n< > groups*/

/*
**  Portable analogue of the OpenVMS string descriptor
**  (struct dsc$descriptor_s).  Only the fields actually used by
**  the FAO engine are declared.
*/
typedef	struct	__fao_desc
{
	unsigned short	dsc$w_length;	/* Buffer capacity, bytes	    */
	unsigned char	dsc$b_dtype;	/* Not interpreted, kept for layout */
	unsigned char	dsc$b_class;	/* Not interpreted, kept for layout */
	char		*dsc$a_pointer;	/* Address of the buffer	    */
} fao_desc_t;

/*
**  Static initializer for a descriptor over a char array:
**	char buf[256];
**	fao_desc_t dsc = $FAO_DESC(buf);
*/
#define	$FAO_DESC(buf)	{ (unsigned short) sizeof(buf), 0, 0, (buf) }

/*
**  A single FAO parameter: a 64-bit value passed BY VALUE (integer, quadword,
**  time, pointer).  Time 0 means "now", a negative one is a delta.  Callers of
**  __util$fao() MUST cast every parameter to fao_prm_t.
*/
typedef	uint64_t	fao_prm_t;

/*
**  Binary time type of !%T/!%D and UTIL$BINTIM: seconds of the UNIX epoch,
**  time_t by default; a freestanding build defines FAO$T_TIME (and FAO$GETTIME).
*/
#ifndef	FAO$T_TIME
#include	<time.h>
#define	FAO$T_TIME	time_t
#endif

typedef	FAO$T_TIME	fao_time_t;

/*
**  Public routines, see starlet.c for the directives and the time string grammar.
*/
int	__util$fao	(const char *a_ctlstr, unsigned short *a_outlen,
			fao_desc_t *a_outbuf, ...);

int	__util$faol	(const char *a_ctlstr, unsigned short *a_outlen,
			fao_desc_t *a_outbuf,
			const fao_prm_t *a_prmlst, int a_prmcnt);

int	__util$faoc	(const char *a_ctlstr, unsigned short *a_outlen,
			fao_desc_t *a_outbuf, int a_prmcnt, ...);

/*
**  $FAO - format into a buffer with the parameters written plain:
**
**	$FAO("!AZ has !UL file!%S", &l_len, &l_dsc, "BACKUP", 3);
**
**  The macro casts every parameter to fao_prm_t and counts them (0 to 16) with FAO$_NARG and
**  FAO$_EACH of utility_routines.h, as $PUTMSG_FAO and $LOG_FAO do, and calls __util$faoc: a
**  control string that wants more parameters than were given gets 0 for them and FAO$K_NOPRM,
**  never a read past the argument list.
*/
#define	$FAO(ctl, outlen, outbuf, ...)	__util$faoc(ctl, outlen, outbuf, FAO$_NARG(__VA_ARGS__) FAO$_EACH(__VA_ARGS__))

/*
**  $SCAN_FAO - the parsing counterpart of $FAO (scanfao.c): a control string of FAO-style directives
**  READS a text (address + length, no NUL needed) into the destinations of the parameter list.
**  Strict: no implicit blank skipping, every digit counted, every value range checked, the whole
**  input consumed; literal text matches ASCII letters in either case.  Returns a condition value and
**  the offset where the scan stopped.  The directives: scanfao.c and the reference manual.
*/
#define	SCAN$K_MAXOPS	48	/* Directives and literal runs in one compiled control string		*/
#define	SCAN$K_MAXRPT	256	/* Largest [n] repetition (elements)					*/

/*
**  One compiled element of a control string; the fields are private to scanfao.c.  Built by
**  __util$scan_fao_compile(), read-only afterwards: a compiled program may be shared by threads.
*/
typedef struct scan_op_t
{
	uint8_t		code;		/* The kind of the element						*/
	uint8_t		size;		/* 1, 2, 4, 8 - the size of a number's destination			*/
	uint8_t		flags;		/* Modifiers given: {lo,hi}, {#,#}, [#]					*/
	uint8_t		stop;		/* A string field without width also stops at this byte (0 - none)	*/
	uint16_t	width;		/* Exact digit/byte count, 0 - free					*/
	uint16_t	rpt;		/* [n] repetition, 1 - none						*/
	uint16_t	litlen;		/* A literal: its length; !n*c: n					*/
	char		chr;		/* !n*c: the character							*/
	const char	*lit;		/* A literal run inside the control string				*/
	uint64_t	lo, hi;		/* Limits (int64_t bits for a signed field)				*/
} SCAN$OP;

typedef struct scan_prog_t
{
	uint16_t	nops;
	SCAN$OP		ops [SCAN$K_MAXOPS];
} SCAN$PROG;

int	__util$scan_faol	(const char *a_ctl, const char *a_src, size_t a_srclen, size_t *a_pos,
				const fao_prm_t *a_prmlst, int a_prmcnt);

int	__util$scan_faoc	(const char *a_ctl, const char *a_src, size_t a_srclen, size_t *a_pos,
				int a_prmcnt, ...);

int	__util$scan_fao_compile	(const char *a_ctl, SCAN$PROG *a_prog, size_t *a_pos);

int	__util$scan_fao_runl	(const SCAN$PROG *a_prog, const char *a_src, size_t a_srclen, size_t *a_pos,
				const fao_prm_t *a_prmlst, int a_prmcnt);

int	__util$scan_fao_runc	(const SCAN$PROG *a_prog, const char *a_src, size_t a_srclen, size_t *a_pos,
				int a_prmcnt, ...);

/*
**  The parameters written plain, cast and counted (0 to 16) by FAO$_NARG/FAO$_EACH, as $FAO does:
**
**	if ( !(1 & (l_sts = $SCAN_FAO("!UB{1,63}.!UW{1,1023}", l_txt, l_len, &l_pos, $U8(&l_area), $U16(&l_node)))) )
**		... column l_pos + 1 ...
*/
#define	$SCAN_FAO(ctl, src, srclen, pos, ...)		__util$scan_faoc(ctl, src, srclen, pos, FAO$_NARG(__VA_ARGS__) FAO$_EACH(__VA_ARGS__))
#define	$SCAN_FAO_ASC(ctl, asc, pos, ...)		__util$scan_faoc(ctl, $ASCPTR(asc), $ASCLEN(asc), pos, FAO$_NARG(__VA_ARGS__) FAO$_EACH(__VA_ARGS__))
#define	$SCAN_FAO_RUN(prog, src, srclen, pos, ...)	__util$scan_fao_runc(prog, src, srclen, pos, FAO$_NARG(__VA_ARGS__) FAO$_EACH(__VA_ARGS__))

/*
**  Typed destinations: $U8(&l_byte) is the address as a fao_prm_t, but only if it IS an uint8_t *.
**  The exact <stdint.h> type is required, not only the width: on LP64 Linux uint64_t is unsigned
**  long, so $U64 refuses an unsigned long long *; on ILP32 (ARMv7) size_t and uint32_t are the same
**  type, so $U32(&size) compiles there and fails only on 64 bits.  Another pointer type is a constraint violation the
**  compiler reports (an error by default in GCC 14 and later; -Werror=incompatible-pointer-types for
**  older GCC and Clang).  The same width with the other signedness (int16_t * to $U16) is only a
**  -Wpointer-sign warning: it stores the right number of bytes.  NULL is accepted ("check only": a
**  string is still checked against its capacity).  For an array ([n], !%I, !%M, !%6, !%U) pass the array
**  itself: $U8(l_mac), not $U8(&l_mac).  Caps, limits and counts are values, written plain.
*/
static inline fao_prm_t	__scan$u8	(uint8_t *a_p)		{ return (fao_prm_t) (uintptr_t) a_p; }
static inline fao_prm_t	__scan$u16	(uint16_t *a_p)		{ return (fao_prm_t) (uintptr_t) a_p; }
static inline fao_prm_t	__scan$u32	(uint32_t *a_p)		{ return (fao_prm_t) (uintptr_t) a_p; }
static inline fao_prm_t	__scan$u64	(uint64_t *a_p)		{ return (fao_prm_t) (uintptr_t) a_p; }
static inline fao_prm_t	__scan$s8	(int8_t *a_p)		{ return (fao_prm_t) (uintptr_t) a_p; }
static inline fao_prm_t	__scan$s16	(int16_t *a_p)		{ return (fao_prm_t) (uintptr_t) a_p; }
static inline fao_prm_t	__scan$s32	(int32_t *a_p)		{ return (fao_prm_t) (uintptr_t) a_p; }
static inline fao_prm_t	__scan$s64	(int64_t *a_p)		{ return (fao_prm_t) (uintptr_t) a_p; }
static inline fao_prm_t	__scan$ascp	(ASC *a_p)		{ return (fao_prm_t) (uintptr_t) a_p; }
static inline fao_prm_t	__scan$charp	(char *a_p)		{ return (fao_prm_t) (uintptr_t) a_p; }
static inline fao_prm_t	__scan$sizep	(size_t *a_p)		{ return (fao_prm_t) (uintptr_t) a_p; }
static inline fao_prm_t	__scan$dscp	(fao_desc_t *a_p)	{ return (fao_prm_t) (uintptr_t) a_p; }

#define	$U8(p)		__scan$u8(p)		/* !UB !XB !OB !ZB, [n] of them, !%I !%M !%6 !%U (octets)	*/
#define	$U16(p)		__scan$u16(p)		/* !UW !XW !OW !ZW						*/
#define	$U32(p)		__scan$u32(p)		/* !UL !XL !OL !ZL						*/
#define	$U64(p)		__scan$u64(p)		/* !UQ !XQ !OQ !ZQ						*/
#define	$S8(p)		__scan$s8(p)		/* !SB								*/
#define	$S16(p)		__scan$s16(p)		/* !SW								*/
#define	$S32(p)		__scan$s32(p)		/* !SL								*/
#define	$S64(p)		__scan$s64(p)		/* !SQ								*/
#define	$ASCP(p)	__scan$ascp(p)		/* !AC								*/
#define	$CHARP(p)	__scan$charp(p)		/* the buffer of !AZ and !AD					*/
#define	$SIZEP(p)	__scan$sizep(p)		/* the length of !AD						*/
#define	$DSCP(p)	__scan$dscp(p)		/* !AS								*/

int	__util$bintim	(const char *a_timstr, fao_time_t *a_timadr);

int	__util$gettim	(fao_time_t *a_timadr);

int	__util$asctim	(unsigned short *a_outlen, fao_desc_t *a_outbuf,
			const fao_time_t *a_timadr, int a_cvtflg);

int	__util$add_times	(const fao_time_t *a_tim1, const fao_time_t *a_tim2,
			fao_time_t *a_result);

int	__util$sub_times	(const fao_time_t *a_tim1, const fao_time_t *a_tim2,
			fao_time_t *a_result);

#ifdef	__cplusplus
}
#endif

#endif	/* __STARLET$H__ */

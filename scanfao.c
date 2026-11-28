/*
**++
**
**  FACILITY:	STARLET - Portable analogues of OpenVMS system services
**
**  MODULE:	scanfao.c
**
**  ABSTRACT:	UTIL$SCAN_FAO - the parsing counterpart of UTIL$FAO.  A control string of FAO-style directives is
**		matched against an input text (address + length, no NUL needed); the fields go to the addresses of
**		the parameter list.  Two forms share one engine: the interpreter (__util$scan_faol/c) decodes one
**		directive at a time from the control string, the compiled form (__util$scan_fao_compile +
**		__util$scan_fao_runl/c) decodes the whole control string once into a SCAN$PROGHDR.
**
**		Strict by default: no implicit blank skipping, every digit counted, every value range checked,
**		the whole input consumed.  The routines return a condition value (FAO$K_*) and the offset where
**		the scan stopped, so a message can name the column.
**
**		Directives (n - decimal count; [..] {..} - optional modifiers of a number):
**		  text		 matched byte for byte; an ASCII letter matches either case ("threshold" = "THRESHOLD")
**		  !!		 one '!'
**		  !n*c		 exactly n copies of c, either case of a letter (n defaults to 1): "!1*{" - '{' after a number
**		  !_  !0_  !n_	 at least 1 / 0 / n blanks (SP, HT)
**		  !/		 a line end: LF, CR LF, a CR at the end of the input, or the end of the input
**		  !.		 the end of a word: one or more blanks (taken), or a CR, a LF, the end of the input (not taken)
**		  !%#		 the tail of a config line: blanks, an optional "#..." comment, a line end (as !/)
**		  !+		 the end of the control string: the rest of the input is the caller's (*a_pos says where)
**		  !nUx !nZx	 unsigned decimal, x = B W L Q (uint8_t .. uint64_t); n - exactly n digits
**		  !nSx		 signed decimal, an optional '-' (no '+'), then digits (n counts the digits)
**		  !nXx  !nOx	 hexadecimal (0-9 a-f A-F, no "0x") / octal
**		    {lo,hi}	 limits, inside the type's own; {#,#} - from the parameter list (before the address)
**		    [n]		 n elements in a row, no separator, into an array; [#] - n from the parameter list
**		  !AC		 a string into an ASC (NUL-terminated, at most ASC$K_SZ - 1)
**		  !AZ		 cap, buffer: a NUL-terminated string
**		  !AD		 cap, buffer, size_t *len: as !AZ and the length
**		  !AS		 fao_desc_t *: dsc$w_length is the capacity on input, the length on output, no NUL
**		    A string without a width runs to a blank, CR, LF, NUL, the end of the input, or the byte that
**		    follows the directive in the control string ("!AC:!UW" stops the name at ':', "!AC!%#" at '#';
**		    a letter stops it in either case, as a literal).
**		    With !nA? - exactly n bytes, any.
**		  !%I  !%M	 IPv4 a.b.c.d (no leading zeros) into 4 octets; MAC aa:bb:cc:dd:ee:ff or aa-bb-.. into 6
**		  !%6  !%U	 IPv6 (RFC 4291 text forms) into 16 octets; UUID 8-4-4-4-12 into 16 octets
**
**		  !-		 the skip prefix of a field (!-UL, !-8XL[4], !-AC, !-%I): checked in full, no destination taken;
**				 the values a field takes before its destination ({#,#}, [#], the cap of !AZ/!AD) are still taken
**
**		A NULL destination address checks the field (a string's capacity too) and stores nothing.  A failed field never writes its
**		destination (an [n] array included); the fields before it are written.
**
**		The compiled program is a header (SCAN$PROGHDR) over the caller's array of SCAN$OP; __util$scan_fao_nops() counts
**		the elements a control string needs.  The interpreter needs no array and has no limit of elements.
**
**		No static mutable state, no locale (the digits and the ASCII case folding come from tables), no heap, no errno: thread-safe.
**		The only C RTL routines are memcpy(), memmove(), memcmp() and memset().
**
**  AUTHOR:	StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)
**
**  CREATION DATE:  28-NOV-2026
**
**  MODIFICATION HISTORY:
**
**	X.01-00		28-NOV-2026	RRL
**		Initial version (StarLet 1.9.0), from the design study: the directive set above, the !%# comment
**		directive, literals matched without regard to the case of ASCII letters, the compiled form, the
**		typed destination wrappers of starlet.h ($U8 ... $DSCP).  Against the prototype: an own IPv6
**		parser instead of inet_pton() (no <arpa/inet.h>, builds on Windows and freestanding), a MAC
**		separator other than ':' or '-' (a NUL included) refused, a {lo,hi} limit up to UINT64_MAX, the
**		[n] scratch array aligned, a failed compile leaves an empty program, NULL arguments and a negative
**		count return STS$K_ERROR, a NULL string destination still checks the capacity (a dry run gives
**		the status of the real one).
**
**	X.01-01		28-NOV-2026	RRL
**		StarLet 1.9.1, from the first real user (skshow): the skip prefix !- of a field (no parameter for
**		its destination); the word end !. (blanks, or a line end or the end of the input ahead); the
**		program in the caller's storage - SCAN$PROGHDR {nops, cap, ops} replaces SCAN$PROG (a 1.9.0
**		use of SCAN$PROG no longer compiles), the shared walk s_scan$walk() of __util$scan_fao_compile()
**		and the new __util$scan_fao_nops(), FAO$K_PRGOVF where the program is full (was FAO$K_BADDIR
**		past SCAN$K_MAXOPS) or past 65535 elements; SCAN$OP 40 -> 24 bytes (u.t / u.n).
**
**--
*/

#define	__MODULE__	"SCANFAO"
#define	__IDENT__	"X.01-01"
#define	__REV__		"1.1.0"

#include	<stdarg.h>
#include	<stdint.h>
#include	<stddef.h>
#include	<string.h>

#include	"starlet.h"

#if	defined(__GNUC__) || defined(__clang__)
#define	SCAN$NOINLINE	__attribute__((noinline))
#else
#define	SCAN$NOINLINE
#endif

/*
**  The codes of the compiled elements (SCAN$OP.code) and their flags (SCAN$OP.flags)
*/
enum	{
	SCAN$K_OP_LIT = 1,		/* Literal run, matched byte for byte		*/
	SCAN$K_OP_CHR,			/* !n*c - exactly n copies of c			*/
	SCAN$K_OP_BLANKS,		/* !_ one or more, !0_ zero or more SP/HT	*/
	SCAN$K_OP_EOL,			/* !/ - [CR] LF or the end of the input		*/
	SCAN$K_OP_COMMENT,		/* !%# - blanks, an optional #..., a line end	*/
	SCAN$K_OP_REST,			/* !+ - stop here, the rest is the caller's	*/
	SCAN$K_OP_BOUND,		/* !. - blanks, or a line end / the end ahead	*/
	SCAN$K_OP_UNS,			/* !U? !Z? - unsigned decimal			*/
	SCAN$K_OP_SGN,			/* !S? - signed decimal				*/
	SCAN$K_OP_HEX,			/* !X? - hexadecimal				*/
	SCAN$K_OP_OCT,			/* !O? - octal					*/
	SCAN$K_OP_AC,			/* !AC - into an ASC				*/
	SCAN$K_OP_AZ,			/* !AZ - cap, buffer: NUL-terminated		*/
	SCAN$K_OP_AD,			/* !AD - cap, buffer, &length			*/
	SCAN$K_OP_AS,			/* !AS - fao_desc_t: capacity in, length out	*/
	SCAN$K_OP_IP4,			/* !%I - dotted IPv4 into 4 octets		*/
	SCAN$K_OP_MAC,			/* !%M - aa:bb:cc:dd:ee:ff into 6 octets	*/
	SCAN$K_OP_IP6,			/* !%6 - IPv6 into 16 octets			*/
	SCAN$K_OP_UUID			/* !%U - 8-4-4-4-12 into 16 octets		*/
	};

#define	SCAN$M_RANGE	0x01		/* {lo,hi} given						*/
#define	SCAN$M_RANGEPRM	0x02		/* {#,#}: the limits come from the parameter list		*/
#define	SCAN$M_RPTPRM	0x04		/* [#]: the count comes from the parameter list			*/
#define	SCAN$M_SKIP	0x08		/* !-: the field is checked, no destination is taken		*/

static	const char	s_noinput [1] = "";	/* Stands for a NULL input of length 0: no arithmetic on NULL	*/

#define	SCAN$K_STOP	3		/* Internal: !+ reached, a success (odd) that ends the scan	*/
#define	SCAN$K_IP6TXT	45		/* The longest IPv6 text, INET6_ADDRSTRLEN - 1			*/

/*
**  Digit value of a byte: 0..15, 0xff - not a digit of any base.  A table, not isxdigit(): no locale.
*/
static	const uint8_t	s_digval [256] = {
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	};

/*
**  ASCII case folding of the literals (always case-insensitive): A-Z -> a-z, every other byte (UTF-8 too) unchanged.  A table,
**  not tolower(): no locale.
*/
#define	$SCAN_F8(b)	(b), (b)+1, (b)+2, (b)+3, (b)+4, (b)+5, (b)+6, (b)+7
static	const uint8_t	s_fold [256] = {
	$SCAN_F8(0x00), $SCAN_F8(0x08), $SCAN_F8(0x10), $SCAN_F8(0x18), $SCAN_F8(0x20), $SCAN_F8(0x28), $SCAN_F8(0x30), $SCAN_F8(0x38),
	0x40, $SCAN_F8(0x61), $SCAN_F8(0x69), $SCAN_F8(0x71), 0x79, 0x7a, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f,
	$SCAN_F8(0x60), $SCAN_F8(0x68), $SCAN_F8(0x70), $SCAN_F8(0x78),
	$SCAN_F8(0x80), $SCAN_F8(0x88), $SCAN_F8(0x90), $SCAN_F8(0x98), $SCAN_F8(0xa0), $SCAN_F8(0xa8), $SCAN_F8(0xb0), $SCAN_F8(0xb8),
	$SCAN_F8(0xc0), $SCAN_F8(0xc8), $SCAN_F8(0xd0), $SCAN_F8(0xd8), $SCAN_F8(0xe0), $SCAN_F8(0xe8), $SCAN_F8(0xf0), $SCAN_F8(0xf8),
	};
#undef	$SCAN_F8

#define	$SCAN_FOLD(c)		(s_fold [(unsigned char) (c)])
#define	$SCAN_ISBLANK(c)	( ((c) == ' ') || ((c) == '\t') )
#define	$SCAN_ISDIGIT(c)	( ((unsigned char)((c) - '0')) < 10u )

/*
**  The parameter list as the engine walks it
*/
typedef struct scan_prm_t
{
	const fao_prm_t	*lst;
	int		cnt, idx;
} SCAN$PRM;

/*
**  Where the scan is
*/
typedef struct scan_in_t
{
	const char	*src;
	size_t		len;
	size_t		*ppos;		/* The position lives in its own word: kept next to len, GCC moved {len, pos} as one
					16-byte vector around each call and stalled on the 8-byte store of pos (store forwarding)	*/
} SCAN$IN;

static	inline	int	s_scan$get_prm (
		SCAN$PRM	*a_prm,
		fao_prm_t	*a_val
		)
{
	if ( a_prm->idx >= a_prm->cnt )
		return	FAO$K_NOPRM;

	*a_val = a_prm->lst [a_prm->idx++];

	return	STS$K_SUCCESS;
}

static	inline	void	s_scan$store (
		void		*a_dst,
		unsigned	a_size,
		uint64_t	a_val
		)
{
	switch ( a_size )
		{
		case 1:	*(uint8_t *) a_dst  = (uint8_t) a_val;	break;
		case 2:	*(uint16_t *) a_dst = (uint16_t) a_val;	break;
		case 4:	*(uint32_t *) a_dst = (uint32_t) a_val;	break;
		default: *(uint64_t *) a_dst = a_val;		break;
		}
}

/*
**  The limits of a type: unsigned 0..2^(8*size)-1, signed -2^(8*size-1)..2^(8*size-1)-1 (as int64_t bits)
*/
static	void	s_scan$type_limits (
		unsigned	a_signed,
		unsigned	a_size,
		uint64_t	*a_lo,
		uint64_t	*a_hi
		)
{
unsigned	l_bits = a_size * 8;

	if ( !a_signed )
		{
		*a_lo = 0;
		*a_hi = (l_bits == 64) ? UINT64_MAX : ((UINT64_C(1) << l_bits) - 1);
		return;
		}

	*a_hi = (l_bits == 64) ? (uint64_t) INT64_MAX : ((UINT64_C(1) << (l_bits - 1)) - 1);
	*a_lo = (uint64_t) (-(int64_t) *a_hi - 1);
}

/*
**++
**  S_SCAN$CTL_LIMIT - one limit of a {lo,hi} modifier: an optional '-', then decimal digits.
**
**  INPUT:
**	a_ctl	- the control string at the limit
**	a_signed - the field is signed: the limit is an int64_t, otherwise an uint64_t
**
**  OUTPUT:
**	*a_val	- the limit (int64_t bits for a signed field)
**
**  RETURN:
**	The address past the limit, NULL - no digit, a '-' on an unsigned field, beyond the 64-bit type
**--
*/
static	inline	const char *s_scan$ctl_limit (
	const	char		*a_ctl,
		unsigned	a_signed,
		uint64_t	*a_val
		)
{
uint64_t	l_mag = 0;
unsigned	l_neg = 0, l_n = 0, l_d;

	if ( *a_ctl == '-' )
		l_neg = 1, a_ctl++;

	for ( ; $SCAN_ISDIGIT (*a_ctl); a_ctl++, l_n++ )
		{
		l_d = (unsigned) (*a_ctl - '0');

		/* 19 digits always fit 64 bits; from the 20th on, the check (constants: no run-time division)	*/
		if ( (l_n >= 19) && ((l_mag > UINT64_MAX / 10) || ((l_mag == UINT64_MAX / 10) && (l_d > UINT64_MAX % 10))) )
			return	NULL;

		l_mag = l_mag * 10 + l_d;
		}

	if ( !l_n )
		return	NULL;

	if ( !a_signed )
		{
		if ( l_neg && l_mag )
			return	NULL;

		*a_val = l_mag;
		return	a_ctl;
		}

	if ( l_mag > (l_neg ? (uint64_t) INT64_MAX + 1 : (uint64_t) INT64_MAX) )
		return	NULL;

	*a_val = l_neg ? (uint64_t) 0 - l_mag : l_mag;

	return	a_ctl;
}

/*
**  The byte a string field without a width stops at: the literal byte that follows the directive in the
**  control string, if any ('#' before !%#).  Blanks, CR and LF stop it anyway.  It is a literal, so it matches
**  either case of an ASCII letter, as the literal itself does.
*/
static	char	s_scan$peek_stop (
	const	char		*a_ctl
		)
{
	if ( !*a_ctl )
		return	0;

	if ( *a_ctl != '!' )
		return	*a_ctl;

	a_ctl++;

	if ( *a_ctl == '!' )
		return	'!';

	if ( (a_ctl [0] == '%') && (a_ctl [1] == '#') )
		return	'#';

	while ( $SCAN_ISDIGIT (*a_ctl) )
		a_ctl++;

	return	( (*a_ctl == '*') && a_ctl [1] ) ? a_ctl [1] : 0;
}

/*
**++
**  S_SCAN$PARSE - decode one element of the control string: a literal run or one directive.
**
**  INPUT:
**	*a_pp	- the control string at the element (not at its NUL)
**
**  OUTPUT:
**	*a_op	- the element
**	*a_pp	- past the element
**
**  RETURN:
**	STS$K_SUCCESS, FAO$K_BADDIR - unknown, malformed or truncated directive, impossible limits
**--
*/
static	int	s_scan$parse (
	const	char		**a_pp,
		SCAN$OP		*a_op
		)
{
const char	*l_p = *a_pp, *l_q;
unsigned	l_width = 0, l_haswidth = 0, l_signed = 0, l_skip = 0;
uint64_t	l_lo, l_hi, l_tlo, l_thi;
char		l_dir;

	memset (a_op, 0, sizeof(*a_op));
	a_op->rpt = 1;

	if ( *l_p != '!' )				/* A literal run up to the next '!'	*/
		{
		l_q = l_p;

		while ( *l_q && (*l_q != '!') )
			l_q++;

		if ( (size_t) (l_q - l_p) > UINT16_MAX )
			return	FAO$K_BADDIR;

		a_op->code = SCAN$K_OP_LIT;
		a_op->u.t.lit = l_p;
		a_op->u.t.len = (uint16_t) (l_q - l_p);
		*a_pp = l_q;

		return	STS$K_SUCCESS;
		}

	l_p++;

	if ( *l_p == '-' )				/* !-: a field without its destination	*/
		l_skip = 1, l_p++;

	if ( $SCAN_ISDIGIT (*l_p) )
		{
		l_haswidth = 1;

		for ( ; $SCAN_ISDIGIT (*l_p); l_p++ )
			if ( (l_width = l_width * 10 + (unsigned) (*l_p - '0')) > UINT16_MAX )
				return	FAO$K_BADDIR;
		}

	/* The skip prefix belongs to the fields only: the numbers, the strings, the addresses	*/
	if ( l_skip && !( (l_p [0] == 'U') || (l_p [0] == 'Z') || (l_p [0] == 'S') || (l_p [0] == 'X') || (l_p [0] == 'O') || (l_p [0] == 'A')
		|| ((l_p [0] == '%') && (l_p [1] != '#')) ) )
		return	FAO$K_BADDIR;

	a_op->flags = l_skip ? SCAN$M_SKIP : 0;

	switch ( (l_dir = *l_p++) )
		{
		case '!':
			if ( l_haswidth )
				return	FAO$K_BADDIR;

			a_op->code = SCAN$K_OP_LIT;
			a_op->u.t.lit = l_p - 1;
			a_op->u.t.len = 1;
			break;

		case '*':
			if ( !*l_p || (l_haswidth && !l_width) )
				return	FAO$K_BADDIR;

			a_op->code = SCAN$K_OP_CHR;
			a_op->u.t.chr = *l_p++;
			a_op->u.t.len = (uint16_t) (l_haswidth ? l_width : 1);
			break;

		case '_':
			a_op->code = SCAN$K_OP_BLANKS;
			a_op->u.t.len = (uint16_t) (l_haswidth ? l_width : 1);
			break;

		case '/':
		case '+':
		case '.':
			if ( l_haswidth )
				return	FAO$K_BADDIR;

			a_op->code = (l_dir == '/') ? SCAN$K_OP_EOL : (l_dir == '+') ? SCAN$K_OP_REST : SCAN$K_OP_BOUND;
			break;

		case 'U':
		case 'Z':
		case 'S':
		case 'X':
		case 'O':
			switch ( *l_p++ )
				{
				case 'B':	a_op->size = 1;	break;
				case 'W':	a_op->size = 2;	break;
				case 'L':	a_op->size = 4;	break;
				case 'Q':	a_op->size = 8;	break;
				default:	return	FAO$K_BADDIR;
				}

			if ( l_haswidth && !l_width )
				return	FAO$K_BADDIR;

			l_signed = (l_dir == 'S');
			a_op->code = l_signed ? SCAN$K_OP_SGN : (l_dir == 'X') ? SCAN$K_OP_HEX : (l_dir == 'O') ? SCAN$K_OP_OCT : SCAN$K_OP_UNS;
			a_op->width = (uint16_t) l_width;
			s_scan$type_limits (l_signed, a_op->size, &l_tlo, &l_thi);
			a_op->u.n.lo = l_tlo;
			a_op->u.n.hi = l_thi;

			for ( ;; )				/* Modifiers: {lo,hi} and [n], in any order, each once	*/
				{
				if ( (*l_p == '{') && !(a_op->flags & (SCAN$M_RANGE | SCAN$M_RANGEPRM)) )
					{
					if ( (l_p [1] == '#') && (l_p [2] == ',') && (l_p [3] == '#') && (l_p [4] == '}') )
						{
						a_op->flags |= SCAN$M_RANGEPRM;
						l_p += 5;
						continue;
						}

					if ( !(l_p = s_scan$ctl_limit (l_p + 1, l_signed, &l_lo)) || (*l_p != ',') )
						return	FAO$K_BADDIR;

					if ( !(l_p = s_scan$ctl_limit (l_p + 1, l_signed, &l_hi)) || (*l_p != '}') )
						return	FAO$K_BADDIR;

					l_p++;

					/* Limits inside the type and lo <= hi: "!UB{0,300}" is the programmer's error	*/
					if ( l_signed ? (((int64_t) l_lo > (int64_t) l_hi) || ((int64_t) l_lo < (int64_t) l_tlo) || ((int64_t) l_hi > (int64_t) l_thi))
						: ((l_lo > l_hi) || (l_hi > l_thi)) )
						return	FAO$K_BADDIR;

					a_op->u.n.lo = l_lo;
					a_op->u.n.hi = l_hi;
					a_op->flags |= SCAN$M_RANGE;
					continue;
					}

				if ( (*l_p == '[') && (a_op->rpt == 1) && !(a_op->flags & SCAN$M_RPTPRM) )
					{
					if ( (l_p [1] == '#') && (l_p [2] == ']') )
						{
						a_op->flags |= SCAN$M_RPTPRM;
						l_p += 3;
						continue;
						}

					l_width = 0;

					for ( l_p++; $SCAN_ISDIGIT (*l_p); l_p++ )
						if ( (l_width = l_width * 10 + (unsigned) (*l_p - '0')) > SCAN$K_MAXRPT )
							return	FAO$K_BADDIR;

					if ( (*l_p != ']') || !l_width )
						return	FAO$K_BADDIR;

					l_p++;
					a_op->rpt = (uint16_t) l_width;
					continue;
					}

				break;
				}
			break;

		case 'A':
			switch ( *l_p++ )
				{
				case 'C':	a_op->code = SCAN$K_OP_AC;	break;
				case 'Z':	a_op->code = SCAN$K_OP_AZ;	break;
				case 'D':	a_op->code = SCAN$K_OP_AD;	break;
				case 'S':	a_op->code = SCAN$K_OP_AS;	break;
				default:	return	FAO$K_BADDIR;
				}

			if ( l_haswidth && !l_width )
				return	FAO$K_BADDIR;

			a_op->width = (uint16_t) l_width;
			a_op->stop = $SCAN_FOLD (s_scan$peek_stop (l_p));	/* Folded: compared with the folded input byte	*/
			break;

		case '%':
			if ( l_haswidth )
				return	FAO$K_BADDIR;

			switch ( *l_p++ )
				{
				case 'I':	a_op->code = SCAN$K_OP_IP4;	break;
				case 'M':	a_op->code = SCAN$K_OP_MAC;	break;
				case '6':	a_op->code = SCAN$K_OP_IP6;	break;
				case 'U':	a_op->code = SCAN$K_OP_UUID;	break;
				case '#':	a_op->code = SCAN$K_OP_COMMENT;	break;
				default:	return	FAO$K_BADDIR;
				}
			break;

		default:				/* Unknown letter, or the NUL of "!" / "!5" at the end	*/
			return	FAO$K_BADDIR;
		}

	*a_pp = l_p;

	return	STS$K_SUCCESS;
}

/*
**++
**  S_SCAN$NUMBER - one number of a numeric directive, checked against [lo, hi].
**
**  INPUT:
**	a_op		- the directive (base from the code, exact width, signedness)
**	a_in		- the input at the field
**	a_lo, a_hi	- the limits (int64_t bits for a signed field)
**
**  OUTPUT:
**	*a_val		- the value (int64_t bits for a signed field)
**	a_in->ppos [0]	- past the field; on an error - the offending byte (FAO$K_BADFLD, FAO$K_EOS)
**			  or the start of the field (FAO$K_RANGE)
**
**  RETURN:
**	STS$K_SUCCESS, FAO$K_BADFLD, FAO$K_EOS, FAO$K_RANGE
**--
*/
static	int	s_scan$number (
	const	SCAN$OP		*a_op,
		SCAN$IN		*a_in,
		uint64_t	a_lo,
		uint64_t	a_hi,
		uint64_t	*a_val
		)
{
const unsigned char *l_s = (const unsigned char *) a_in->src;
size_t		l_p = a_in->ppos [0], l_start = l_p, l_n = 0, l_end;
uint64_t	l_v = 0, l_lim;
unsigned	l_base, l_d, l_ovf = 0, l_neg = 0, l_safe;
int64_t		l_sv;

	/* UINT64_MAX / base as constants: a run-time 64-bit division per field costs more than the whole field	*/
	if ( a_op->code == SCAN$K_OP_HEX )
		l_base = 16, l_lim = UINT64_MAX / 16, l_safe = 15;
	else if ( a_op->code == SCAN$K_OP_OCT )
		l_base = 8, l_lim = UINT64_MAX / 8, l_safe = 21;
	else	l_base = 10, l_lim = UINT64_MAX / 10, l_safe = 19;

	if ( (a_op->code == SCAN$K_OP_SGN) && (l_p < a_in->len) && (l_s [l_p] == '-') )
		l_neg = 1, l_p++;

	l_end = a_in->len;

	if ( a_op->width && (a_op->width < l_end - l_p) )
		l_end = l_p + a_op->width;

	for ( ; (l_p < l_end) && ((l_d = s_digval [l_s [l_p]]) < l_base); l_p++, l_n++ )
		{
		if ( l_n < l_safe )			/* Up to l_safe digits cannot overflow 64 bits		*/
			l_v = l_v * l_base + l_d;
		else if ( l_ovf || (l_v > l_lim) || ((l_v * l_base) > (UINT64_MAX - l_d)) )
			l_ovf = 1;			/* Keep counting digits: the field ends where the digits end	*/
		else	l_v = l_v * l_base + l_d;
		}

	if ( !l_n || (l_n < a_op->width) )
		{
		a_in->ppos [0] = l_p;
		return	(l_p >= a_in->len) ? FAO$K_EOS : FAO$K_BADFLD;
		}

	if ( a_op->code != SCAN$K_OP_SGN )
		{
		if ( l_ovf || (l_v < a_lo) || (l_v > a_hi) )
			return	a_in->ppos [0] = l_start, FAO$K_RANGE;

		*a_val = l_v;
		}
	else	{
		if ( l_ovf || (l_v > (l_neg ? (uint64_t) INT64_MAX + 1 : (uint64_t) INT64_MAX)) )
			return	a_in->ppos [0] = l_start, FAO$K_RANGE;

		/* -(l_v - 1) - 1: no signed overflow at INT64_MIN, no implementation-defined conversion	*/
		l_sv = l_neg ? (l_v ? -(int64_t) (l_v - 1) - 1 : 0) : (int64_t) l_v;

		if ( (l_sv < (int64_t) a_lo) || (l_sv > (int64_t) a_hi) )
			return	a_in->ppos [0] = l_start, FAO$K_RANGE;

		*a_val = (uint64_t) l_sv;
		}

	a_in->ppos [0] = l_p;

	return	STS$K_SUCCESS;
}

/*
**  The [n] repetition of a numeric directive: all elements are decoded into a scratch array before the destination is
**  written.  Kept out of line: its scratch array must not weigh on the frame of the common one-number case.
*/
static	SCAN$NOINLINE	int	s_scan$numeric_rpt (
	const	SCAN$OP		*a_op,
		SCAN$IN		*a_in,
		unsigned	a_rpt,
		uint64_t	a_lo,
		uint64_t	a_hi,
		fao_prm_t	a_dst
		)
{
uint64_t	l_tmp [SCAN$K_MAXRPT];		/* 8-byte aligned: element i of any size is aligned at i * size	*/
uint64_t	l_val;
int		l_sts;
const unsigned char *l_s;
uint8_t		*l_dst = (uint8_t *) (uintptr_t) a_dst;

	/* Fast path of a hex key: !2XB[n] without limits - every digit checked first, then decoded straight in place	*/
	if ( (a_op->code == SCAN$K_OP_HEX) && (a_op->size == 1) && (a_op->width == 2) && !(a_op->flags & (SCAN$M_RANGE | SCAN$M_RANGEPRM)) )
		{
		l_s = (const unsigned char *) a_in->src + a_in->ppos [0];

		for ( size_t i = 0; i < 2 * (size_t) a_rpt; i++ )
			if ( (a_in->ppos [0] + i >= a_in->len) || (s_digval [l_s [i]] > 15) )
				return	a_in->ppos [0] += i, (a_in->ppos [0] >= a_in->len) ? FAO$K_EOS : FAO$K_BADFLD;

		if ( l_dst )
			for ( unsigned i = 0; i < a_rpt; i++ )
				l_dst [i] = (uint8_t) ((s_digval [l_s [2 * i]] << 4) | s_digval [l_s [2 * i + 1]]);

		a_in->ppos [0] += 2 * (size_t) a_rpt;

		return	STS$K_SUCCESS;
		}

	for ( unsigned i = 0; i < a_rpt; i++ )
		{
		if ( !(1 & (l_sts = s_scan$number (a_op, a_in, a_lo, a_hi, &l_val))) )
			return	l_sts;

		s_scan$store ((uint8_t *) l_tmp + i * a_op->size, a_op->size, l_val);
		}

	if ( l_dst )
		memcpy (l_dst, l_tmp, (size_t) a_rpt * a_op->size);

	return	STS$K_SUCCESS;
}

/*
**  A numeric directive: limits and count from the parameter list if asked, then one number or the [n] repetition.
*/
static	int	s_scan$numeric (
	const	SCAN$OP		*a_op,
		SCAN$IN		*a_in,
		SCAN$PRM	*a_prm
		)
{
uint64_t	l_lo = a_op->u.n.lo, l_hi = a_op->u.n.hi, l_tlo, l_thi, l_val;
fao_prm_t	l_arg, l_dst;
unsigned	l_rpt = a_op->rpt;
int		l_sts;

	if ( a_op->flags & SCAN$M_RANGEPRM )
		{
		if ( !(1 & (l_sts = s_scan$get_prm (a_prm, &l_lo))) || !(1 & (l_sts = s_scan$get_prm (a_prm, &l_hi))) )
			return	l_sts;

		s_scan$type_limits (a_op->code == SCAN$K_OP_SGN, a_op->size, &l_tlo, &l_thi);

		if ( (a_op->code == SCAN$K_OP_SGN) ? (((int64_t) l_lo > (int64_t) l_hi) || ((int64_t) l_lo < (int64_t) l_tlo) || ((int64_t) l_hi > (int64_t) l_thi))
						: ((l_lo > l_hi) || (l_hi > l_thi)) )
			return	FAO$K_BADDIR;
		}

	if ( a_op->flags & SCAN$M_RPTPRM )
		{
		if ( !(1 & (l_sts = s_scan$get_prm (a_prm, &l_arg))) )
			return	l_sts;

		if ( !l_arg || (l_arg > SCAN$K_MAXRPT) )
			return	FAO$K_BADDIR;

		l_rpt = (unsigned) l_arg;
		}

	if ( a_op->flags & SCAN$M_SKIP )
		l_dst = 0;
	else if ( !(1 & (l_sts = s_scan$get_prm (a_prm, &l_dst))) )
		return	l_sts;

	if ( l_rpt == 1 )
		{
		if ( !(1 & (l_sts = s_scan$number (a_op, a_in, l_lo, l_hi, &l_val))) )
			return	l_sts;

		if ( l_dst )
			s_scan$store ((void *) (uintptr_t) l_dst, a_op->size, l_val);

		return	STS$K_SUCCESS;
		}

	return	s_scan$numeric_rpt (a_op, a_in, l_rpt, l_lo, l_hi, l_dst);
}

/*
**  A string directive: the extent first, then the capacity check, then the copy - a refused string writes nothing.
*/
static	int	s_scan$string (
	const	SCAN$OP		*a_op,
		SCAN$IN		*a_in,
		SCAN$PRM	*a_prm
		)
{
const char	*l_s = a_in->src + a_in->ppos [0];
size_t		l_n = 0, l_left = a_in->len - a_in->ppos [0];
fao_prm_t	l_cap = 0, l_dst, l_lenadr = 0;
int		l_sts;
char		l_c;
ASC		*l_asc;
fao_desc_t	*l_dsc;

	if ( (a_op->code == SCAN$K_OP_AZ) || (a_op->code == SCAN$K_OP_AD) )
		if ( !(1 & (l_sts = s_scan$get_prm (a_prm, &l_cap))) )
			return	l_sts;

	/* !-AZ and !-AD take the capacity (a value), not the addresses	*/
	if ( a_op->flags & SCAN$M_SKIP )
		l_dst = 0;
	else	{
		if ( !(1 & (l_sts = s_scan$get_prm (a_prm, &l_dst))) )
			return	l_sts;

		if ( a_op->code == SCAN$K_OP_AD )
			if ( !(1 & (l_sts = s_scan$get_prm (a_prm, &l_lenadr))) )
				return	l_sts;
		}

	if ( a_op->width )
		{
		if ( a_op->width > l_left )
			return	a_in->ppos [0] = a_in->len, FAO$K_EOS;

		l_n = a_op->width;
		}
	else	{
		for ( ; l_n < l_left; l_n++ )
			{
			l_c = l_s [l_n];

			if ( $SCAN_ISBLANK (l_c) || (l_c == '\r') || (l_c == '\n') || !l_c )
				break;

			if ( a_op->stop && ($SCAN_FOLD (l_c) == a_op->stop) )
				break;
			}

		if ( !l_n )
			return	(l_left ? FAO$K_BADFLD : FAO$K_EOS);
		}

	/*
	**  The capacity is checked whether or not there is a destination, so that a dry run (NULL) gives the status of
	**  the real one.  The capacity of !AS lives in its descriptor: with a NULL descriptor there is none to check; a
	**  descriptor with a NULL dsc$a_pointer is checked and gets the length, nothing is copied.
	*/
	switch ( a_op->code )
		{
		case SCAN$K_OP_AC:
			if ( l_n > ASC$K_SZ - 1 )
				return	FAO$K_TOOLONG;

			if ( (l_asc = (ASC *) (uintptr_t) l_dst) )
				{
				memcpy (l_asc->sts, l_s, l_n);
				l_asc->sts [l_n] = '\0';
				l_asc->len = (unsigned char) l_n;
				}
			break;

		case SCAN$K_OP_AS:
			if ( (l_dsc = (fao_desc_t *) (uintptr_t) l_dst) )
				{
				if ( l_n > l_dsc->dsc$w_length )
					return	FAO$K_TOOLONG;

				if ( l_dsc->dsc$a_pointer )
					memcpy (l_dsc->dsc$a_pointer, l_s, l_n);

				l_dsc->dsc$w_length = (unsigned short) l_n;
				}
			break;

		default:				/* !AZ, !AD: the cap counts the NUL; a NULL buffer still gets its length stored	*/
			if ( l_n >= l_cap )
				return	FAO$K_TOOLONG;

			if ( l_dst )
				{
				memcpy ((char *) (uintptr_t) l_dst, l_s, l_n);
				((char *) (uintptr_t) l_dst) [l_n] = '\0';
				}

			if ( l_lenadr )
				*(size_t *) (uintptr_t) l_lenadr = l_n;
			break;
		}

	a_in->ppos [0] += l_n;

	return	STS$K_SUCCESS;
}

/*
**  !%I - four decimal octets 0..255 with dots, no leading zeros ("010" is octal to inet_aton(), so it is refused)
*/
static	int	s_scan$ip4 (
		SCAN$IN		*a_in,
		uint8_t		*a_out
		)
{
const unsigned char *l_s = (const unsigned char *) a_in->src;
size_t		l_p = a_in->ppos [0], l_beg;
unsigned	l_v;
uint8_t		l_o [4];

	for ( int i = 0; i < 4; i++ )
		{
		if ( i )
			{
			if ( l_p >= a_in->len )
				return	a_in->ppos [0] = l_p, FAO$K_EOS;

			if ( l_s [l_p] != '.' )
				return	a_in->ppos [0] = l_p, FAO$K_BADFLD;

			l_p++;
			}

		for ( l_beg = l_p, l_v = 0; (l_p < a_in->len) && $SCAN_ISDIGIT (l_s [l_p]) && (l_p - l_beg < 4); l_p++ )
			l_v = l_v * 10 + (l_s [l_p] - '0');

		if ( l_p == l_beg )
			return	a_in->ppos [0] = l_p, (l_p >= a_in->len) ? FAO$K_EOS : FAO$K_BADFLD;

		if ( (l_p - l_beg > 3) || (l_v > 255) || ((l_s [l_beg] == '0') && (l_p - l_beg > 1)) )
			return	a_in->ppos [0] = l_beg, FAO$K_BADFLD;

		l_o [i] = (uint8_t) l_v;
		}

	if ( a_out )
		memcpy (a_out, l_o, 4);

	a_in->ppos [0] = l_p;

	return	STS$K_SUCCESS;
}

/*
**  !%M (6 groups, ':' or '-', the same throughout) and !%U (8-4-4-4-12 with '-'): groups of exact hex digit counts.
**  A hex digit right after the last group is refused: "aa:bb:cc:dd:ee:fff" is not a MAC.
*/
static	int	s_scan$hexgroups (
		SCAN$IN		*a_in,
	const	uint8_t		*a_grp,
		int		a_ngrp,
		char		a_sep,
		uint8_t		*a_out,
		size_t		a_outlen
		)
{
const unsigned char *l_s = (const unsigned char *) a_in->src;
size_t		l_p = a_in->ppos [0], l_k = 0;
uint8_t		l_o [16], l_hi = 0;
unsigned	l_d, l_half = 0;

	for ( int g = 0; g < a_ngrp; g++ )
		{
		if ( g )
			{
			if ( l_p >= a_in->len )
				return	a_in->ppos [0] = l_p, FAO$K_EOS;

			if ( !a_sep )				/* The MAC's first separator fixes the rest	*/
				{
				if ( (l_s [l_p] != ':') && (l_s [l_p] != '-') )
					return	a_in->ppos [0] = l_p, FAO$K_BADFLD;

				a_sep = (char) l_s [l_p];
				}

			if ( l_s [l_p] != (unsigned char) a_sep )
				return	a_in->ppos [0] = l_p, FAO$K_BADFLD;

			l_p++;
			}

		for ( unsigned i = 0; i < a_grp [g]; i++, l_p++ )
			{
			if ( l_p >= a_in->len )
				return	a_in->ppos [0] = l_p, FAO$K_EOS;

			if ( (l_d = s_digval [l_s [l_p]]) > 15 )
				return	a_in->ppos [0] = l_p, FAO$K_BADFLD;

			if ( (l_half ^= 1) )
				l_hi = (uint8_t) (l_d << 4);
			else	l_o [l_k++] = (uint8_t) (l_hi | l_d);
			}
		}

	if ( (l_p < a_in->len) && (s_digval [l_s [l_p]] <= 15) )
		return	a_in->ppos [0] = l_p, FAO$K_BADFLD;

	if ( a_out )
		memcpy (a_out, l_o, a_outlen);

	a_in->ppos [0] = l_p;

	return	STS$K_SUCCESS;
}

static	const uint8_t	s_macgrp [6]	= { 2, 2, 2, 2, 2, 2 };
static	const uint8_t	s_uuidgrp [5]	= { 8, 4, 4, 4, 12 };

/*
**  The dotted IPv4 tail of an IPv6 text: exactly a.b.c.d over the whole of a_s, the rules of inet_pton(AF_INET):
**  decimal octets 0..255, no leading zero.  Returns 1 - good.
*/
static	int	s_scan$ip6_v4tail (
	const	unsigned char	*a_s,
		size_t		a_n,
		uint8_t		*a_o
		)
{
size_t		l_p = 0, l_beg;
unsigned	l_v;

	for ( int i = 0; i < 4; i++ )
		{
		if ( i && ((l_p >= a_n) || (a_s [l_p++] != '.')) )
			return	0;

		for ( l_beg = l_p, l_v = 0; (l_p < a_n) && $SCAN_ISDIGIT (a_s [l_p]); l_p++ )
			if ( ((l_p > l_beg) && (a_s [l_beg] == '0')) || ((l_v = l_v * 10 + (a_s [l_p] - '0')) > 255) )
				return	0;

		if ( l_p == l_beg )
			return	0;

		a_o [i] = (uint8_t) l_v;
		}

	return	(l_p == a_n);
}

/*
**++
**  S_SCAN$IP6_TEXT - an IPv6 address in the text forms of RFC 4291 2.2, with the rules of inet_pton(AF_INET6):
**  1 to 4 hex digits per group, one "::" for one or more zero groups, an optional dotted IPv4 tail in the last
**  32 bits.  Own code, not inet_pton(): no <arpa/inet.h> (Windows, freestanding), no locale.
**
**  INPUT:
**	a_s, a_n - the text, only hex digits, ':' and '.'
**
**  OUTPUT:
**	a_o	- 16 octets, network order
**
**  RETURN:
**	1 - a good address, 0 - not one
**--
*/
static	int	s_scan$ip6_text (
	const	unsigned char	*a_s,
		size_t		a_n,
		uint8_t		*a_o
		)
{
uint8_t		l_o [16];
size_t		l_p = 0, l_beg;
unsigned	l_v, l_d, l_nd, l_k = 0, l_tail;
int		l_gap = -1;

	memset (l_o, 0, sizeof(l_o));

	if ( (a_n >= 2) && (a_s [0] == ':') && (a_s [1] == ':') )
		l_gap = 0, l_p = 2;
	else if ( a_n && (a_s [0] == ':') )
		return	0;

	while ( l_p < a_n )
		{
		for ( l_beg = l_p, l_v = 0, l_nd = 0; (l_p < a_n) && ((l_d = s_digval [a_s [l_p]]) <= 15); l_p++, l_nd++ )
			{
			if ( l_nd == 4 )
				return	0;

			l_v = (l_v << 4) | l_d;
			}

		if ( (l_p < a_n) && (a_s [l_p] == '.') )
			{
			if ( (l_k > 12) || !s_scan$ip6_v4tail (a_s + l_beg, a_n - l_beg, l_o + l_k) )
				return	0;

			l_k += 4;
			break;
			}

		if ( !l_nd || (l_k > 14) )
			return	0;

		l_o [l_k++] = (uint8_t) (l_v >> 8);
		l_o [l_k++] = (uint8_t) l_v;

		if ( l_p == a_n )
			break;

		l_p++;					/* A ':' - the run holds nothing else here	*/

		if ( (l_p < a_n) && (a_s [l_p] == ':') )
			{
			if ( l_gap >= 0 )
				return	0;

			l_gap = (int) l_k;
			l_p++;
			continue;
			}

		if ( l_p == a_n )			/* A single trailing ':'			*/
			return	0;
		}

	if ( l_gap >= 0 )
		{
		if ( l_k == 16 )			/* "::" stands for one zero group at least	*/
			return	0;

		l_tail = l_k - (unsigned) l_gap;
		memmove (l_o + 16 - l_tail, l_o + l_gap, l_tail);
		memset (l_o + l_gap, 0, 16 - l_tail - (unsigned) l_gap);
		}
	else if ( l_k != 16 )
		return	0;

	memcpy (a_o, l_o, 16);

	return	1;
}

/*
**  !%6 - the run of hex digits, ':' and '.' (at most 45 bytes, INET6_ADDRSTRLEN - 1); a bad one is FAO$K_BADFLD at its start
*/
static	int	s_scan$ip6 (
		SCAN$IN		*a_in,
		uint8_t		*a_out
		)
{
const unsigned char *l_s = (const unsigned char *) a_in->src + a_in->ppos [0];
size_t		l_n = 0, l_left = a_in->len - a_in->ppos [0];
uint8_t		l_o [16];

	while ( (l_n < l_left) && ((s_digval [l_s [l_n]] <= 15) || (l_s [l_n] == ':') || (l_s [l_n] == '.')) )
		if ( ++l_n > SCAN$K_IP6TXT )
			return	FAO$K_BADFLD;

	if ( !l_n )
		return	l_left ? FAO$K_BADFLD : FAO$K_EOS;

	if ( !s_scan$ip6_text (l_s, l_n, l_o) )
		return	FAO$K_BADFLD;

	if ( a_out )
		memcpy (a_out, l_o, 16);

	a_in->ppos [0] += l_n;

	return	STS$K_SUCCESS;
}

/*
**  !/ - a line end: LF, CR LF, a CR at the end of the input, or the end of the input.  A CR followed by anything
**  else is FAO$K_NOMATCH at the CR.
*/
static	inline	int	s_scan$eol (
		SCAN$IN		*a_in
		)
{
const char	*l_s = a_in->src;
size_t		l_p = a_in->ppos [0];

	if ( l_p >= a_in->len )
		return	STS$K_SUCCESS;

	if ( l_s [l_p] == '\n' )
		return	a_in->ppos [0] = l_p + 1, STS$K_SUCCESS;

	if ( l_s [l_p] != '\r' )
		return	FAO$K_NOMATCH;

	if ( l_p + 1 >= a_in->len )
		return	a_in->ppos [0] = l_p + 1, STS$K_SUCCESS;

	if ( l_s [l_p + 1] == '\n' )
		return	a_in->ppos [0] = l_p + 2, STS$K_SUCCESS;

	return	FAO$K_NOMATCH;
}

/*
**  !%# - the tail of a configuration line: blanks, an optional comment from '#' to the line end, then the line end (!/)
*/
static	int	s_scan$comment (
		SCAN$IN		*a_in
		)
{
const char	*l_s = a_in->src;
size_t		l_p = a_in->ppos [0];

	while ( (l_p < a_in->len) && $SCAN_ISBLANK (l_s [l_p]) )
		l_p++;

	if ( (l_p < a_in->len) && (l_s [l_p] == '#') )
		while ( (l_p < a_in->len) && (l_s [l_p] != '\r') && (l_s [l_p] != '\n') )
			l_p++;

	a_in->ppos [0] = l_p;

	return	s_scan$eol (a_in);
}

/*
**++
**  S_SCAN$EXEC - match one element against the input.
**
**  INPUT:
**	a_op	- the element
**	a_in	- the input, at the current position
**	a_prm	- the parameter list
**
**  OUTPUT:
**	a_in->ppos [0] - past the element, or where it failed
**
**  RETURN:
**	STS$K_SUCCESS, FAO$K_* of a failure; SCAN$K_STOP (odd) for !+ - "stop here, success"
**--
*/
static	int	s_scan$exec (
	const	SCAN$OP		*a_op,
		SCAN$IN		*a_in,
		SCAN$PRM	*a_prm
		)
{
const char	*l_s = a_in->src;
size_t		l_n, l_left = a_in->len - a_in->ppos [0];
fao_prm_t	l_dst;
int		l_sts;

	switch ( a_op->code )
		{
		case SCAN$K_OP_LIT:				/* ASCII letters match either case; every other byte exactly	*/
			if ( (a_op->u.t.len == 1) && l_left && ((l_s [a_in->ppos [0]] == a_op->u.t.lit [0]) || ($SCAN_FOLD (l_s [a_in->ppos [0]]) == $SCAN_FOLD (a_op->u.t.lit [0]))) )
				return	a_in->ppos [0]++, STS$K_SUCCESS;		/* The common one-byte separator	*/

			/* The input mostly has the case of the control string: one memcmp() first, the folding loop if not	*/
			if ( (a_op->u.t.len <= l_left) && !memcmp (l_s + a_in->ppos [0], a_op->u.t.lit, a_op->u.t.len) )
				return	a_in->ppos [0] += a_op->u.t.len, STS$K_SUCCESS;

			for ( l_n = 0; (l_n < a_op->u.t.len) && (l_n < l_left) && ($SCAN_FOLD (l_s [a_in->ppos [0] + l_n]) == $SCAN_FOLD (a_op->u.t.lit [l_n])); l_n++ )
				;

			a_in->ppos [0] += l_n;

			return	(l_n == a_op->u.t.len) ? STS$K_SUCCESS : (l_n == l_left) ? FAO$K_EOS : FAO$K_NOMATCH;

		case SCAN$K_OP_CHR:
			for ( l_n = 0; l_n < a_op->u.t.len; l_n++, a_in->ppos [0]++ )
				if ( a_in->ppos [0] >= a_in->len )
					return	FAO$K_EOS;
				else if ( $SCAN_FOLD (l_s [a_in->ppos [0]]) != $SCAN_FOLD (a_op->u.t.chr) )
					return	FAO$K_NOMATCH;

			return	STS$K_SUCCESS;

		case SCAN$K_OP_BLANKS:
			for ( l_n = 0; (l_n < l_left) && $SCAN_ISBLANK (l_s [a_in->ppos [0] + l_n]); l_n++ )
				;

			a_in->ppos [0] += l_n;

			if ( l_n < a_op->u.t.len )
				return	(l_n == l_left) ? FAO$K_EOS : FAO$K_NOMATCH;

			return	STS$K_SUCCESS;

		case SCAN$K_OP_EOL:
			return	s_scan$eol (a_in);

		case SCAN$K_OP_COMMENT:
			return	s_scan$comment (a_in);

		case SCAN$K_OP_REST:
			return	SCAN$K_STOP;

		case SCAN$K_OP_BOUND:			/* Blanks (taken), or a CR, a LF, the end (left in place)	*/
			if ( !l_left || (l_s [a_in->ppos [0]] == '\r') || (l_s [a_in->ppos [0]] == '\n') )
				return	STS$K_SUCCESS;

			for ( l_n = 0; (l_n < l_left) && $SCAN_ISBLANK (l_s [a_in->ppos [0] + l_n]); l_n++ )
				;

			a_in->ppos [0] += l_n;

			return	l_n ? STS$K_SUCCESS : FAO$K_NOMATCH;

		case SCAN$K_OP_UNS:
		case SCAN$K_OP_SGN:
		case SCAN$K_OP_HEX:
		case SCAN$K_OP_OCT:
			return	s_scan$numeric (a_op, a_in, a_prm);

		case SCAN$K_OP_AC:
		case SCAN$K_OP_AZ:
		case SCAN$K_OP_AD:
		case SCAN$K_OP_AS:
			return	s_scan$string (a_op, a_in, a_prm);

		default:				/* The address directives: one destination each	*/
			if ( a_op->flags & SCAN$M_SKIP )
				l_dst = 0;
			else if ( !(1 & (l_sts = s_scan$get_prm (a_prm, &l_dst))) )
				return	l_sts;

			switch ( a_op->code )
				{
				case SCAN$K_OP_IP4:	return	s_scan$ip4 (a_in, (uint8_t *) (uintptr_t) l_dst);
				case SCAN$K_OP_MAC:	return	s_scan$hexgroups (a_in, s_macgrp, 6, 0, (uint8_t *) (uintptr_t) l_dst, 6);
				case SCAN$K_OP_UUID:	return	s_scan$hexgroups (a_in, s_uuidgrp, 5, '-', (uint8_t *) (uintptr_t) l_dst, 16);
				case SCAN$K_OP_IP6:	return	s_scan$ip6 (a_in, (uint8_t *) (uintptr_t) l_dst);
				default:		return	FAO$K_BADDIR;
				}
		}
}

/*
**  The common end of a scan: !+ is a success at any position, otherwise the whole input must be consumed
*/
static	inline	int	s_scan$finish (
		int		a_sts,
		SCAN$IN		*a_in,
		size_t		*a_pos
		)
{
	if ( a_sts == SCAN$K_STOP )
		a_sts = STS$K_SUCCESS;
	else if ( (1 & a_sts) && (a_in->ppos [0] != a_in->len) )
		a_sts = FAO$K_TRAIL;

	if ( a_pos )
		*a_pos = a_in->ppos [0];

	return	a_sts;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	UTIL$SCAN_FAOL - scan a text by a control string, the interpreter form: one directive at a time is decoded
**	and matched.  A fault of the control string (FAO$K_BADDIR) shows only when the scan reaches it.
**
**  FORMAL PARAMETERS:
**
**	a_ctl:		zero-terminated control string
**	a_src:		the text (need not be zero-terminated); may be NULL when a_srclen is 0
**	a_srclen:	its length
**	a_pos:		(may be NULL) receives the offset where the scan stopped
**	a_prmlst:	the parameters: destination addresses, and the caps, limits and counts the directives ask for
**	a_prmcnt:	their number
**
**  IMPLICIT INPUTS:
**
**	None
**
**  IMPLICIT OUTPUTS:
**
**	The destinations of the fields.  *a_pos: past the text on success, past the consumed part with !+, the
**	offending byte or the start of the offending field on a failure (DESCRIPTION of the manual)
**
**  RETURN VALUE:
**
**	STS$K_SUCCESS, or the first failure: FAO$K_NOMATCH, FAO$K_BADFLD, FAO$K_RANGE, FAO$K_TRAIL, FAO$K_EOS,
**	FAO$K_TOOLONG; FAO$K_BADDIR (control string), FAO$K_NOPRM (too few parameters) - programmer's errors;
**	STS$K_ERROR - a_ctl is NULL, a_src is NULL with a_srclen > 0, a_prmlst is NULL with a_prmcnt > 0,
**	a_prmcnt < 0 (*a_pos is not written)
**
**--
*/
int	__util$scan_faol (
	const	char		*a_ctl,
	const	char		*a_src,
		size_t		a_srclen,
		size_t		*a_pos,
	const	fao_prm_t	*a_prmlst,
		int		a_prmcnt
		)
{
size_t		l_pos = 0;
SCAN$IN		l_in = { a_src, a_srclen, &l_pos };
SCAN$PRM	l_prm = { a_prmlst, a_prmcnt, 0 };
SCAN$OP		l_op;
int		l_sts = STS$K_SUCCESS;

	if ( !a_ctl || (!a_src && a_srclen) || (a_prmcnt < 0) || (!a_prmlst && a_prmcnt) )
		return	STS$K_ERROR;

	if ( !a_src )
		l_in.src = s_noinput;

	while ( *a_ctl )
		{
		if ( !(1 & (l_sts = s_scan$parse (&a_ctl, &l_op))) )
			break;

		if ( !(1 & (l_sts = s_scan$exec (&l_op, &l_in, &l_prm))) )
			break;

		if ( l_sts == SCAN$K_STOP )
			{
			if ( *a_ctl )				/* !+ must end the control string, as the compiler demands	*/
				l_sts = FAO$K_BADDIR;
			break;
			}
		}

	return	s_scan$finish (l_sts, &l_in, a_pos);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	UTIL$SCAN_FAOC - the counted varargs form for the $SCAN_FAO macro: the parameters are gathered into an array
**	(at most FAO$K_MAXPRM) and scanned by __util$scan_faol().
**
**  FORMAL PARAMETERS:
**
**	a_ctl, a_src, a_srclen, a_pos:	as __util$scan_faol()
**	a_prmcnt:	the number of the fao_prm_t parameters that follow
**	...:		the parameters, each a fao_prm_t
**
**  RETURN VALUE:
**
**	As __util$scan_faol()
**
**--
*/
int	__util$scan_faoc (
	const	char		*a_ctl,
	const	char		*a_src,
		size_t		a_srclen,
		size_t		*a_pos,
		int		a_prmcnt,
		...
		)
{
fao_prm_t	l_lst [FAO$K_MAXPRM];
int		l_cnt = (a_prmcnt > FAO$K_MAXPRM) ? FAO$K_MAXPRM : a_prmcnt;
va_list		l_ap;

	if ( a_prmcnt < 0 )
		return	STS$K_ERROR;

	va_start (l_ap, a_prmcnt);

	for ( int i = 0; i < l_cnt; i++ )
		l_lst [i] = va_arg (l_ap, fao_prm_t);

	va_end (l_ap);

	return	__util$scan_faol (a_ctl, a_src, a_srclen, a_pos, l_lst, l_cnt);
}

/*
**++
**  S_SCAN$WALK - decode a whole control string: into an array of elements, or only to count them.
**
**  INPUT:
**	a_ctl	- the control string
**	a_ops	- the array of elements; NULL - count only (each element is decoded into a scratch one)
**	a_cap	- the elements a_ops holds (not looked at for a NULL a_ops: the limit is then UINT16_MAX)
**
**  OUTPUT:
**	*a_nops	- the number of elements, on success
**	*a_pos	- (may be NULL) on a failure: the offset of the element that is bad or does not fit
**
**  RETURN:
**	STS$K_SUCCESS, FAO$K_BADDIR, FAO$K_PRGOVF
**--
*/
static	int	s_scan$walk (
	const	char		*a_ctl,
		SCAN$OP		*a_ops,
		unsigned	a_cap,
		unsigned	*a_nops,
		size_t		*a_pos
		)
{
const char	*l_p = a_ctl, *l_at;
SCAN$OP		l_scratch, *l_op;
unsigned	l_n = 0;
int		l_sts = STS$K_SUCCESS;

	if ( !a_ops )
		a_cap = UINT16_MAX;

	while ( *l_p )
		{
		l_at = l_p;

		if ( l_n >= a_cap )
			l_sts = FAO$K_PRGOVF;
		else	{
			l_op = a_ops ? &a_ops [l_n] : &l_scratch;

			if ( !(1 & s_scan$parse (&l_p, l_op)) || ((l_op->code == SCAN$K_OP_REST) && *l_p) )
				l_sts = FAO$K_BADDIR;
			}

		if ( !(1 & l_sts) )
			{
			if ( a_pos )
				*a_pos = (size_t) (l_at - a_ctl);

			return	l_sts;
			}

		l_n++;
		}

	*a_nops = l_n;

	return	STS$K_SUCCESS;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	UTIL$SCAN_FAO_COMPILE - decode a control string once into a program for __util$scan_fao_runl/c().  Every
**	fault of the control string is found here, whatever input comes later.  The elements go to the caller's
**	array of the program ($SCAN_PROG, $SCAN_PROG_STATIC, $SCAN_PROG_INIT).
**
**  FORMAL PARAMETERS:
**
**	a_ctl:		zero-terminated control string; it must outlive the program (the literals point into it)
**	a_prog:		the program: a_prog->ops and a_prog->cap are the caller's array, a_prog->nops receives the
**			number of elements; read-only afterwards, may be shared by threads
**	a_pos:		(may be NULL) on FAO$K_BADDIR - the offset of the bad element in the control string, on
**			FAO$K_PRGOVF - the offset of the first element that does not fit
**
**  RETURN VALUE:
**
**	STS$K_SUCCESS; FAO$K_BADDIR - a bad directive, !+ not at the end; FAO$K_PRGOVF - more elements than
**	a_prog->cap (__util$scan_fao_nops() tells how many); on both the program is left empty (run, it
**	matches only an empty input); STS$K_ERROR - a_ctl or a_prog is NULL, a_prog->ops is NULL with a
**	non-zero a_prog->cap
**
**--
*/
int	__util$scan_fao_compile (
	const	char		*a_ctl,
		SCAN$PROGHDR	*a_prog,
		size_t		*a_pos
		)
{
unsigned	l_n = 0;
int		l_sts;

	if ( !a_ctl || !a_prog || (!a_prog->ops && a_prog->cap) )
		return	STS$K_ERROR;

	a_prog->nops = 0;

	/* A zero capacity (a SCAN$PROGHDR zeroed, not declared by $SCAN_PROG) has no array: the first element overflows	*/
	if ( !a_prog->ops )
		{
		if ( !*a_ctl )
			return	STS$K_SUCCESS;

		if ( a_pos )
			*a_pos = 0;

		return	FAO$K_PRGOVF;
		}

	if ( 1 & (l_sts = s_scan$walk (a_ctl, a_prog->ops, a_prog->cap, &l_n, a_pos)) )
		a_prog->nops = (uint16_t) l_n;

	return	l_sts;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	UTIL$SCAN_FAO_NOPS - the number of elements a control string compiles into: the capacity its
**	SCAN$PROGHDR needs.  The whole control string is checked, as by __util$scan_fao_compile().
**
**  FORMAL PARAMETERS:
**
**	a_ctl:		zero-terminated control string
**	a_nops:		receives the number of elements, on success
**	a_pos:		(may be NULL) on FAO$K_BADDIR - the offset of the bad element in the control string, on
**			FAO$K_PRGOVF - the offset of the element 65536
**
**  RETURN VALUE:
**
**	STS$K_SUCCESS; FAO$K_BADDIR - as __util$scan_fao_compile(); FAO$K_PRGOVF - more than 65535 elements;
**	STS$K_ERROR - a_ctl or a_nops is NULL
**
**--
*/
int	__util$scan_fao_nops (
	const	char		*a_ctl,
		unsigned	*a_nops,
		size_t		*a_pos
		)
{
	if ( !a_ctl || !a_nops )
		return	STS$K_ERROR;

	return	s_scan$walk (a_ctl, NULL, 0, a_nops, a_pos);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	UTIL$SCAN_FAO_RUNL - scan a text by a compiled program.
**
**  FORMAL PARAMETERS:
**
**	a_prog:		the program of __util$scan_fao_compile()
**	a_src, a_srclen, a_pos, a_prmlst, a_prmcnt:	as __util$scan_faol()
**
**  RETURN VALUE:
**
**	As __util$scan_faol(); FAO$K_BADDIR only for limits or a count from the parameter list that do not fit;
**	STS$K_ERROR - a_prog is NULL, a_prog->nops is more than a_prog->cap or not 0 with a NULL a_prog->ops,
**	or a NULL as for __util$scan_faol()
**
**--
*/
int	__util$scan_fao_runl (
	const	SCAN$PROGHDR	*a_prog,
	const	char		*a_src,
		size_t		a_srclen,
		size_t		*a_pos,
	const	fao_prm_t	*a_prmlst,
		int		a_prmcnt
		)
{
size_t		l_pos = 0;
SCAN$IN		l_in = { a_src, a_srclen, &l_pos };
SCAN$PRM	l_prm = { a_prmlst, a_prmcnt, 0 };
int		l_sts = STS$K_SUCCESS;

	if ( !a_prog || (!a_src && a_srclen) || (a_prmcnt < 0) || (!a_prmlst && a_prmcnt)
		|| (a_prog->nops > a_prog->cap) || (!a_prog->ops && a_prog->nops) )
		return	STS$K_ERROR;

	if ( !a_src )
		l_in.src = s_noinput;

	for ( unsigned i = 0; i < a_prog->nops; i++ )
		if ( !(1 & (l_sts = s_scan$exec (&a_prog->ops [i], &l_in, &l_prm))) || (l_sts == SCAN$K_STOP) )
			break;

	return	s_scan$finish (l_sts, &l_in, a_pos);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	UTIL$SCAN_FAO_RUNC - the counted varargs form of __util$scan_fao_runl(), for the $SCAN_FAO_RUN macro.
**
**  RETURN VALUE:
**
**	As __util$scan_fao_runl()
**
**--
*/
int	__util$scan_fao_runc (
	const	SCAN$PROGHDR	*a_prog,
	const	char		*a_src,
		size_t		a_srclen,
		size_t		*a_pos,
		int		a_prmcnt,
		...
		)
{
fao_prm_t	l_lst [FAO$K_MAXPRM];
int		l_cnt = (a_prmcnt > FAO$K_MAXPRM) ? FAO$K_MAXPRM : a_prmcnt;
va_list		l_ap;

	if ( a_prmcnt < 0 )
		return	STS$K_ERROR;

	va_start (l_ap, a_prmcnt);

	for ( int i = 0; i < l_cnt; i++ )
		l_lst [i] = va_arg (l_ap, fao_prm_t);

	va_end (l_ap);

	return	__util$scan_fao_runl (a_prog, a_src, a_srclen, a_pos, l_lst, l_cnt);
}

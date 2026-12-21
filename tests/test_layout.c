/*
**++
**
**  FACILITY:  starlet - regression tests
**
**  ABSTRACT:	StarLet 1.11.0 (TheWorks 49-68, 49-76), built in strict ISO C11 (C_EXTENSIONS OFF, see CMakeLists.txt):
**	- FAO$_NARG() counts 0 parameters as 0: the GNU ", ##__VA_ARGS__" keeps its comma in a strict mode, and
**	  "$LOG_FAO(sev, text)" counted 1 and passed an empty parameter; $FAO() with none, one and sixteen.
**	- The structures with pointers (ILE2, ILE3, EMSG_RECORD, EMSG_RECORD_DESC, KWDENT, OPTS, SYM_REC) are
**	  naturally aligned inside the pack 1 of utility_routines.h: each pointer member at an offset that is a
**	  multiple of the alignment of a pointer, and the size too (an array of them) - a static table with a
**	  pointer at an odd offset does not link on macOS arm64.  Checked at compile time for all seven, and a static
**	  table of ILE2, ILE3, KWDENT, OPTS and SYM_REC is built here, so a link on such a target tries it.
**
**  MODULE:  test_layout.c
**
**  AUTHORS: RRL
**
**  CREATION DATE:  21-DEC-2026
**
**--
*/

/* Strict C11 hides POSIX: a program built so asks for it, as utility_routines.h needs (clock_gettime, strnlen, ...) */
#define	_DEFAULT_SOURCE	1

#define __MODULE__ "TST$"
#define __FAC__ "TST"

#include "starlet.h"

#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <stdint.h>

#include "test_harness.h"

#define	ALIGNED$(t, m)	( (offsetof(t, m) % _Alignof(void *)) == 0 )
#define	SIZED$(t)	( (sizeof(t) % _Alignof(void *)) == 0 )

_Static_assert( ALIGNED$(ILE2, ptr) && SIZED$(ILE2), "ILE2: ptr aligned, size a multiple");
_Static_assert( ALIGNED$(ILE3, ptr) && ALIGNED$(ILE3, retlen) && SIZED$(ILE3), "ILE3: pointers aligned");
_Static_assert( ALIGNED$(EMSG_RECORD, facname) && SIZED$(EMSG_RECORD), "EMSG_RECORD: facname aligned");
_Static_assert( ALIGNED$(EMSG_RECORD_DESC, link) && ALIGNED$(EMSG_RECORD_DESC, msgrec) && ALIGNED$(EMSG_RECORD_DESC, facname)
	&& SIZED$(EMSG_RECORD_DESC), "EMSG_RECORD_DESC: pointers aligned");
_Static_assert( ALIGNED$(KWDENT, ptr) && SIZED$(KWDENT), "KWDENT: ptr aligned");
_Static_assert( ALIGNED$(OPTS, ptr) && SIZED$(OPTS), "OPTS: ptr aligned, size a multiple");
_Static_assert( ALIGNED$(SYM_REC, sym) && SIZED$(SYM_REC), "SYM_REC: sym aligned");

/* Static initialized tables with pointers - what failed to link on macOS arm64 */
static	char		s_buf [32];
static	unsigned short	s_rl;
static	const ILE2	s_ile2 [] = { {1, sizeof(s_buf), s_buf}, {2, sizeof(s_buf), s_buf} };
static	const ILE3	s_ile3 [] = { {1, sizeof(s_buf), s_buf, &s_rl}, {2, sizeof(s_buf), s_buf, &s_rl} };
static	const OPTS	s_opts [] = { {.name = {$ASCINI("one")}, .ptr = s_buf, .sz = sizeof(s_buf), .type = OPTS$K_STR},
				      {.name = {$ASCINI("two")}, .ptr = s_buf, .sz = sizeof(s_buf), .type = OPTS$K_STR} };
static	const KWDENT	s_kwd [] = { {.kwd = {$ASCINI("A")}, .ptr = s_buf}, {.kwd = {$ASCINI("B")}, .ptr = s_buf} };
static	const SYM_REC	s_sym [] = { {1, 3, "one"}, {2, 3, "two"} };

int	main (void)
{
char		l_out [256];
unsigned short	l_len = 0;
fao_desc_t	l_dsc = $FAO_DESC(l_out);

	CHECK( FAO$_NARG() == 0, "FAO$_NARG() is %d, not 0", FAO$_NARG());
	CHECK( FAO$_NARG(7) == 1, "FAO$_NARG(7) is %d, not 1", FAO$_NARG(7));
	CHECK( FAO$_NARG(1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16) == 16, "FAO$_NARG of 16 is %d", FAO$_NARG(1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16));

	CHECK( (1 & $FAO("plain text", &l_len, &l_dsc)) && (l_len == 10) && !memcmp(l_out, "plain text", 10), "$FAO with no parameter");
	CHECK( (1 & $FAO("!UL-!AZ", &l_len, &l_dsc, 42, "x")) && (l_len == 4) && !memcmp(l_out, "42-x", 4), "$FAO with two");
	CHECK( (1 & $FAO("!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL!UL", &l_len, &l_dsc, 1,2,3,4,5,6,7,8,9,0,1,2,3,4,5,6))
		&& (l_len == 16) && !memcmp(l_out, "1234567890123456", 16), "$FAO with sixteen");

	/* $LOG_FAO with no parameter: compiles in strict C11 and logs */
	CHECK( STS$K_INFO == $LOG_FAO(STS$K_INFO, "test_layout: a record with no parameter"), "$LOG_FAO with no parameter");

	CHECK( (s_ile2[1].ptr == s_buf) && (s_ile3[1].retlen == &s_rl) && (s_opts[1].ptr == s_buf) && (s_kwd[1].ptr == s_buf)
		&& !strcmp(s_sym[1].sym, "two"), "the static tables read back");

	TEST_DONE();
}

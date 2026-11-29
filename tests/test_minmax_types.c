/*
**++
**  FACILITY:  utility_routines - regression tests
**
**  ABSTRACT:  The compile-time side of $MIN, $MAX and $RANGE (1.9.2), ctest minmax_types through
**	cmake/check_minmax_types.cmake: integer operands of each width and sign (bool, char, short,
**	int, long, 64-bit, an enum, a bit-field) compile without a warning under -Wall -Wextra
**	-Wconversion -Wsign-conversion, in C and in C++ (98, 11, 17); with -DMM_KIND_<k> one operand
**	that is not an integer of up to 64 bits must not compile, for that reason.  Compiled only
**	(-fsyntax-only), never run.
**
**  AUTHOR:  StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)
**
**  CREATION DATE:  29-NOV-2026
**
**  MODULE:  test_minmax_types.c
**--
*/
#include <stdint.h>
#include <stddef.h>
#include "utility_routines.h"

enum	mm_e { MM$E_A = 1, MM$E_B = 7 };

struct	mm_bits_t
	{
	unsigned	v_lo : 5;
	int		v_hi : 3;
	};

int	mm_ok (int i, unsigned u, size_t z, int64_t s, uint64_t q, enum mm_e e, unsigned char c, short h, long l);
int	mm_ok (int i, unsigned u, size_t z, int64_t s, uint64_t q, enum mm_e e, unsigned char c, short h, long l)
{
	return	(int) ($MIN(i, u) + $MAX(z, (size_t) 1) + (size_t) $RANGE(s, (int64_t) i, (int64_t) 9) + (size_t) $MIN(e, MM$E_B)
		+ (size_t) $MAX(c, h) + (size_t) $RANGE(l, -1L, 1L) + (size_t) $MIN(q, (uint64_t) 5));
}

int	mm_ok2 (int a_b, signed char a_sc, unsigned short a_us, struct mm_bits_t a_f);
int	mm_ok2 (int a_b, signed char a_sc, unsigned short a_us, struct mm_bits_t a_f)
{
	return	$MIN(a_b != 0, a_sc) + $MAX(a_us, a_sc) + $RANGE((int) a_f.v_lo, a_f.v_hi, 4);
}

#if	defined(MM_KIND_DOUBLE)
int	mm_bad (double d) { return (int) $MAX(d, 3); }
#elif	defined(MM_KIND_PTR)
int	mm_bad (char *p, char *q) { return $MIN(p, q) != 0; }
#elif	defined(MM_KIND_INT128)
int	mm_bad (__int128 v) { return (int) $RANGE(v, 0, 10); }
#elif	defined(MM_KIND_ENUMCLASS)
enum class mm_ec { A, B };
int	mm_bad (mm_ec v) { return (int) $MIN(v, mm_ec::B); }
#endif

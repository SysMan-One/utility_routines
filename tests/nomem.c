/*
**++
**  FACILITY:  StarLet - regression tests
**
**  MODULE:  tests/nomem.c
**
**  ABSTRACT:  Allocation fault injection, adapted from test/nomem.c of vBACKUP.  Linked into a test image, its
**	malloc, calloc, realloc, the aligned allocators and free stand in front of the allocator that comes next - the
**	C library's, or that of AddressSanitizer in a sanitizer build (dlsym RTLD_NEXT); strdup()/strndup() of the C
**	library call this malloc, as every other internal allocation of the C library does (the glibc manual,
**	"Replacing malloc") - not under a sanitizer, whose own strdup() is used.  A sanitizer runtime linked into
**	the image (Clang's default, GCC -static-libasan) would lose its allocator to this one: CMake leaves the
**	tests out then.  It is an LD_PRELOAD shim made part of the image: no environment is needed, so CTest
**	runs it as any other test.
**
**	Nothing fails until the test arms it: __nomem$arm(N, from) makes the N-th allocation counted from that call
**	fail with ENOMEM - that one alone, or (from != 0) that one and every later one; __nomem$disarm() stops it
**	and says how many allocations were made while it was armed and whether a failure was injected.
**
**	What dlsym allocates while the next allocator is looked up comes from a small static arena, never freed.
**	Linux (glibc, musl) only: dlsym(RTLD_NEXT), symbol interposition by the main image.
**
**  AUTHORS:  StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)
**
**  CREATION DATE:  29-NOV-2026
**
**  MODIFICATION HISTORY:
**
**	29-NOV-2026	RRL	X.01-00 : Initial version, for the allocation sweep of the CLI parser (TheWorks todo of
**				29-NOV-2026: an allocation failure in the CLI parsing was logged, the parse succeeded).
**
**--
*/

#define	__MODULE__	"NOMEM"
#define	__IDENT__	"X.01-00"
#define	__REV__		"1.0.0"

#ifndef	_GNU_SOURCE
#define	_GNU_SOURCE	1
#endif

#include	<dlfcn.h>
#include	<errno.h>
#include	<stdatomic.h>
#include	<stdlib.h>
#include	<string.h>
#include	<unistd.h>

#include	"nomem.h"

static	void *	(*s_malloc)	(size_t);
static	void *	(*s_calloc)	(size_t, size_t);
static	void *	(*s_realloc)	(void *, size_t);
static	void *	(*s_memalign)	(size_t, size_t);
static	void	(*s_free)	(void *);

static	atomic_int	s_armed;
static	atomic_ulong	s_count;
static	unsigned long	s_at;
static	int		s_from, s_hit;

/* What dlsym wants while the next allocator is looked up: zeroes, given out once, never freed */
static	_Alignas(64) unsigned char	s_arena [65536];
static	size_t				s_arenaused;
static	int				s_looking;

static	void *	s_nomem$arena	(
		size_t		a_n
			)
{
void *	l_p;

	a_n	= (a_n + 63) & ~(size_t) 63;

	if ( a_n > (sizeof(s_arena) - s_arenaused) )
		return	NULL;

	l_p	= s_arena + s_arenaused;
	s_arenaused += a_n;

	return	l_p;
}

static	int	s_nomem$inarena	(
	const	void *		a_p
			)
{
	return	((const unsigned char *) a_p >= s_arena) && ((const unsigned char *) a_p < (s_arena + sizeof(s_arena)));
}

/* The next allocator, looked up once: 0 - not to be had yet (inside dlsym) */
static	int	s_nomem$next	(void)
{
	if ( s_free )
		return	1;

	if ( s_looking )
		return	0;

	s_looking	= 1;
	s_malloc	= (void *(*)(size_t)) dlsym(RTLD_NEXT, "malloc");
	s_calloc	= (void *(*)(size_t, size_t)) dlsym(RTLD_NEXT, "calloc");
	s_realloc	= (void *(*)(void *, size_t)) dlsym(RTLD_NEXT, "realloc");
	s_memalign	= (void *(*)(size_t, size_t)) dlsym(RTLD_NEXT, "memalign");

	if ( s_malloc && s_calloc && s_realloc && s_memalign )
		s_free	= (void (*)(void *)) dlsym(RTLD_NEXT, "free");

	s_looking	= 0;

	return	s_free != NULL;
}

/* Is this allocation to fail?  Counted while armed */
static	int	s_nomem$fail	(void)
{
unsigned long	l_n;

	if ( !atomic_load(&s_armed) )
		return	0;

	l_n	= atomic_fetch_add(&s_count, 1) + 1;

	if ( s_from ? (l_n < s_at) : (l_n != s_at) )
		return	0;

	s_hit	= 1;
	errno	= ENOMEM;

	return	1;
}

int	__nomem$active	(void)
{
	return	s_nomem$next();
}

void	__nomem$arm	(
		unsigned long	a_at,
		int		a_from
			)
{
	s_at	= a_at;
	s_from	= a_from;
	s_hit	= 0;
	atomic_store(&s_count, 0);
	atomic_store(&s_armed, 1);
}

unsigned long	__nomem$disarm	(
		int *		a_hit
			)
{
	atomic_store(&s_armed, 0);

	if ( a_hit )
		*a_hit	= s_hit;

	return	atomic_load(&s_count);
}

void *	malloc		(size_t a_n)
{
	if ( !s_nomem$next() )
		return	s_nomem$arena(a_n);

	return	s_nomem$fail() ? NULL : s_malloc(a_n);
}

void *	calloc		(size_t a_n, size_t a_sz)
{
	if ( !s_nomem$next() )
		return	(a_sz && (a_n > ((size_t) -1 / a_sz))) ? NULL : s_nomem$arena(a_n * a_sz);

	return	s_nomem$fail() ? NULL : s_calloc(a_n, a_sz);
}

void	free		(void *a_p)
{
	if ( !a_p || s_nomem$inarena(a_p) || !s_nomem$next() )
		return;

	s_free(a_p);
}

void *	memalign	(size_t a_al, size_t a_n)
{
	if ( !s_nomem$next() )
		return	(a_al <= 64) ? s_nomem$arena(a_n) : NULL;

	return	s_nomem$fail() ? NULL : s_memalign(a_al, a_n);
}

void *	aligned_alloc	(size_t a_al, size_t a_n)	{ return memalign(a_al, a_n); }
void *	valloc		(size_t a_n)			{ return memalign((size_t) sysconf(_SC_PAGESIZE), a_n); }

void *	pvalloc		(size_t a_n)
{
size_t	l_pg = (size_t) sysconf(_SC_PAGESIZE);

	return	memalign(l_pg, (a_n + l_pg - 1) & ~(l_pg - 1));
}

/* A realloc that fails leaves the block as it was; realloc(p, 0) is a free, not an allocation */
void *	realloc		(void *a_p, size_t a_n)
{
	if ( a_p && s_nomem$inarena(a_p) )
		return	NULL;

	if ( !s_nomem$next() )
		return	a_p ? NULL : s_nomem$arena(a_n);

	if ( a_p && !a_n )
		return	s_realloc(a_p, 0);

	return	s_nomem$fail() ? NULL : s_realloc(a_p, a_n);
}

int	posix_memalign	(void **a_pp, size_t a_al, size_t a_n)
{
void *	l_p;

	if ( (a_al < sizeof(void *)) || (a_al & (a_al - 1)) )
		return	EINVAL;

	if ( !(l_p = memalign(a_al, a_n)) )
		return	ENOMEM;

	*a_pp	= l_p;

	return	0;
}

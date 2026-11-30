/*
**++
**  FACILITY:  StarLet - regression tests
**
**  MODULE:  tests/nomem.h
**
**  ABSTRACT:  The arming interface of the allocation fault injection of tests/nomem.c.
**
**	__nomem$arm	- count the allocations from now on and fail the a_at-th one (from 1) with ENOMEM;
**			  a_from != 0: that one and every one after it
**	__nomem$active	- 1 if the next allocator was found (0: a static image, nothing can be injected)
**	__nomem$disarm	- stop; returns the number of allocations made while armed, *a_hit (if not NULL)
**			  says whether a failure was injected
**
**  AUTHORS:  StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)
**
**  CREATION DATE:  29-NOV-2026
**
**  MODIFICATION HISTORY:
**
**	29-NOV-2026	RRL	X.01-00 : Initial version.
**
**--
*/
#ifndef	__NOMEM_H__
#define	__NOMEM_H__	1

int		__nomem$active	(void);
void		__nomem$arm	(unsigned long a_at, int a_from);
unsigned long	__nomem$disarm	(int *a_hit);

#endif	/* __NOMEM_H__ */

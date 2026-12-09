/*
**++
**  FACILITY:  utility_routines - regression tests
**
**  ABSTRACT:  The log ring and a datagram socket which refuses one record (send() is wrapped: the 2nd call fails with
**	EMSGSIZE): only that record is lost and counted (ringfail 1), the others arrive, one per datagram.  Linux, GNU ld --wrap.
**
**  MODULE:  test_logring_dgfail.c
**
**  AUTHOR:  StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)
**
**  CREATION DATE:  8-DEC-2026
**--
*/
#ifndef	_GNU_SOURCE
#define	_GNU_SOURCE	1
#endif
#define	__MODULE__	"DGF$"
#define	__FAC__		"DGF"

#include	<stdio.h>
#include	<string.h>
#include	<errno.h>
#include	<sys/types.h>
#include	<sys/socket.h>

#include	"utility_routines.h"
#include	"starlet.h"
#include	"test_harness.h"

static	int	s_calls;

ssize_t	__real_send (int a_fd, const void *a_buf, size_t a_len, int a_flags);

ssize_t	__wrap_send (int a_fd, const void *a_buf, size_t a_len, int a_flags)
{
	if ( 2 == ++s_calls )
		{
		errno = EMSGSIZE;
		return	-1;
		}

	return	__real_send(a_fd, a_buf, a_len, a_flags);
}

int	main (void)
{
int	l_sv [2], l_k = 0;
char	l_d [4096];
UTIL$LOGSTAT l_st;

	printf("== log ring: a datagram refused ==\n");

	CHECK( 0 == socketpair(AF_UNIX, SOCK_DGRAM, 0, l_sv), "socketpair(SOCK_DGRAM)");
	__util$setlogfd(l_sv[0]);
	CHECK( 1 & __util$logring_init(0, 0, 0, 0), "logring_init()");
	for ( int i = 0; i < 5; i++ )
		$LOG_FAO(STS$K_INFO, "record !SL", i);
	__util$logdrain(NULL);
	while ( 0 < recv(l_sv[1], l_d, sizeof(l_d), MSG_DONTWAIT) )
		l_k++;
	__util$logstat(&l_st);
	CHECK( 4 == l_k && 4 == l_st.written && 1 == l_st.ringfail, "4 datagrams, 1 record refused (%d, written %llu, ringfail %llu)", l_k,
		(unsigned long long) l_st.written, (unsigned long long) l_st.ringfail);
	CHECK( l_st.accepted == l_st.written + l_st.ringfail + l_st.pending, "accepted %llu = written + ringfail + pending (%llu)",
		(unsigned long long) l_st.accepted, (unsigned long long) l_st.pending);
	__util$logring_end(0);
	__util$setlogfd(STDOUT_FILENO);

	TEST_DONE();
}

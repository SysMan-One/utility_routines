/*
**  MODULE:  test_barrier.h - the tests' pthread_barrier_*() on Darwin, which has none (1.9.8: from test_log_misc.c,
**	shared with test_queue_mt.c).  Elsewhere the system's.  Include after <pthread.h>.
*/
#ifndef	__TEST_BARRIER_H__
#define	__TEST_BARRIER_H__	1

#ifdef	__APPLE__
/* Darwin has no pthread_barrier_*(): a stand-in on a mutex and a condition variable, enough for these tests */
typedef struct test_barrier_t {
	pthread_mutex_t	mtx;
	pthread_cond_t	cond;
	unsigned	count, waiting, cycle;
} pthread_barrier_t;

static int	pthread_barrier_init (pthread_barrier_t *a_bar, const void *a_attr, unsigned a_count)
{
	(void) a_attr;
	a_bar->count = a_count;
	a_bar->waiting = a_bar->cycle = 0;
	pthread_mutex_init(&a_bar->mtx, NULL);
	return	pthread_cond_init(&a_bar->cond, NULL);
}

static int	pthread_barrier_wait (pthread_barrier_t *a_bar)
{
unsigned	l_cycle;

	pthread_mutex_lock(&a_bar->mtx);
	l_cycle = a_bar->cycle;
	if ( ++a_bar->waiting == a_bar->count )
		{
		a_bar->waiting = 0;
		a_bar->cycle++;
		pthread_cond_broadcast(&a_bar->cond);
		}
	else	while ( l_cycle == a_bar->cycle )
			pthread_cond_wait(&a_bar->cond, &a_bar->mtx);
	pthread_mutex_unlock(&a_bar->mtx);
	return	0;
}

static int	pthread_barrier_destroy (pthread_barrier_t *a_bar)
{
	pthread_cond_destroy(&a_bar->cond);
	return	pthread_mutex_destroy(&a_bar->mtx);
}
#endif	/* __APPLE__ */

#endif	/* __TEST_BARRIER_H__ */

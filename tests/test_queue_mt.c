/*
**++
**  FACILITY:  utility_routines - regression tests
**
**  ABSTRACT:  The spin lock and the queue routines of utility_routines.h under several threads at once.
**	Meant to run under -fsanitize=thread as well as plain: ThreadSanitizer must report nothing.
**
**	1. A counter and a pair of words kept equal, both plain (not atomic) and changed only under
**	   $LOCK_LONG/$UNLOCK_LONG: the counter must come out exact, the pair never seen unequal.
**	2. NITEM entries on two queues, moved by every thread from one queue to the other at either
**	   end ($REMQHEAD/$REMQTAIL, $INSQHEAD/$INSQTAIL), taken out from the middle ($REMQENT) and moved
**	   inside a queue ($MOVQHEAD/$MOVQTAIL); a thread that holds an entry writes into it (plain).
**	   One more thread reads the counters with $QUECOUNT meanwhile.  At the end each entry is on
**	   exactly one queue, once; both chains are consistent; the counters agree with the chains; the
**	   sum of the visits written into the entries is the number of removals the threads made.
**	3. (1.9.3) A lock that stays taken: $LOCK_LONG gives up with STS$K_ERROR, it does not wait forever
**	   (before 1.9.3 it did).  Not under ThreadSanitizer: the 4 billion tries take too long there.
**	4. (1.9.3) Every thread inserts one and the same free entry at once - two of them into one queue,
**	   two into another - NRACE times: the entry must come out on one queue, once.  Before 1.9.3 the
**	   "on a queue already" check was made before the lock and, on a machine with several CPUs, the
**	   entry was often linked twice.  Each thread's status is checked as well: the two threads of the
**	   queue that did not get the entry are refused with UTIL$S_INQUE, the other two get STS$K_SUCCESS.
**	5. (1.9.3) An entry taken off the middle of one queue ($REMQENT) while the other threads insert it
**	   into another queue (they retry while it is still on the first one), NRACE times: it comes out on
**	   the second queue, once, both chains consistent.  Under ThreadSanitizer this checks that the
**	   removal (release of ENTRY.queue) and the claim (acquire) order the links of the entry.
**
**  AUTHOR:  StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)
**
**  CREATION DATE:  30-NOV-2026
**
**	03-DEC-2026	RRL	1.9.8 : the Darwin stand-in of pthread_barrier_*() from test_barrier.h (macOS CI).
**
**  MODULE:  test_queue_mt.c
**--
*/
#define __MODULE__ "QUEMT$"

#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#include "test_harness.h"
#include "test_barrier.h"			/* Darwin: no pthread_barrier_*() of its own	*/
#include "utility_routines.h"

#define	NTHREAD	4
#define	NLOCK	200000			/* Increments of the counter by each thread		*/
#define	NOPS	100000			/* Queue operations of each thread			*/
#define	NITEM	64
#define	NRACE	20000			/* Part 4: rounds of the same entry inserted by all threads	*/

#if defined(__SANITIZE_THREAD__)
#define	TSAN	1
#elif defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define	TSAN	1
#endif
#endif

typedef struct	{
	ENTRY	e;			/* must be the first member */
	int	id;
	unsigned long	visits;		/* Written by the thread that holds the entry off the queues	*/
} ITEM;

static ITEM	s_it [NITEM];
static __QUEUE	s_que [2] = { QUEUE_INITIALIZER, QUEUE_INITIALIZER };

/* Part 1 */
static int	s_lock;
static unsigned long	s_counter, s_pair_a, s_pair_b;

/* Per-thread results, read by main after the join */
typedef struct	{
	int	idx;
	unsigned long	removed;	/* Entries this thread took off a queue (and put back)	*/
	unsigned long	badsts;		/* A status that is not a success			*/
	unsigned long	torn;		/* Part 1: the pair seen unequal			*/
	unsigned long	badcount;	/* A count out of 0..NITEM				*/
} THREAD_RES;

static THREAD_RES	s_res [NTHREAD];
static int	s_stop;			/* The $QUECOUNT reader runs until this is set (atomic)	*/
static unsigned long	s_peek_bad, s_peeks;

static unsigned s_rand (unsigned *a_seed)
{
unsigned x = *a_seed;

	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;

	return	*a_seed = x;
}

static void *s_lock_thread (void *a_arg)
{
THREAD_RES	*l_res = a_arg;

	for ( int i = 0; i < NLOCK; i++ )
		{
		if ( !(1 & $LOCK_LONG(&s_lock)) )
			{
			l_res->badsts++;
			continue;
			}

		if ( s_pair_a != s_pair_b )
			l_res->torn++;

		s_counter++;
		s_pair_a++;
		s_pair_b = s_pair_a;

		$UNLOCK_LONG(&s_lock);
		}

	return	NULL;
}

static void *s_queue_thread (void *a_arg)
{
THREAD_RES	*l_res = a_arg;
unsigned	l_seed = 0x9e3779b9U * (unsigned) (l_res->idx + 1), l_count, l_r;
ITEM	*l_p;
int	l_sts, l_from;

	for ( int i = 0; i < NOPS; i++ )
		{
		l_r = s_rand(&l_seed);
		l_from = l_r & 1;
		l_p = NULL;

		switch ( (l_r >> 1) % 5 )
			{
			case 0:	/* Take one from the head of a queue	*/
				l_sts = $REMQHEAD(&s_que[l_from], &l_p, &l_count);
				break;

			case 1:	/* ... from the tail	*/
				l_sts = $REMQTAIL(&s_que[l_from], &l_p, &l_count);
				break;

			case 2:	/* A given one, wherever it stands: it may be on the other queue or held by a thread	*/
				l_p = &s_it[(l_r >> 8) % NITEM];
				l_sts = $REMQENT(&s_que[l_from], l_p, &l_count);
				if ( !(1 & l_sts) )
					{
					l_p = NULL;	/* Not on this queue - not an error here	*/
					continue;
					}
				break;

			default:	/* Move a given one inside a queue, if it is there	*/
				l_p = &s_it[(l_r >> 8) % NITEM];
				if ( (l_r >> 4) & 1 )
					$MOVQHEAD(&s_que[l_from], l_p);
				else	$MOVQTAIL(&s_que[l_from], l_p);
				continue;
			}

		if ( !(1 & l_sts) )
			{
			l_res->badsts++;
			continue;
			}

		if ( l_count > NITEM )
			l_res->badcount++;

		if ( !l_p )
			continue;	/* The queue was empty	*/

		/* The entry is ours now: write into it, then put it on the other queue at either end */
		l_res->removed++;
		l_p->visits++;

		if ( (l_r >> 5) & 1 )
			l_sts = $INSQHEAD(&s_que[!l_from], l_p, &l_count);
		else	l_sts = $INSQTAIL(&s_que[!l_from], l_p, &l_count);

		if ( !(1 & l_sts) )
			l_res->badsts++;
		else if ( l_count >= NITEM )
			l_res->badcount++;
		}

	return	NULL;
}

static void *s_peek_thread (void *a_arg)
{
unsigned	l_n;

	(void) a_arg;

	while ( !__atomic_load_n(&s_stop, __ATOMIC_RELAXED) )
		{
		for ( int q = 0; q < 2; q++ )
			{
			l_n = $QUECOUNT(&s_que[q]);
			s_peeks++;

			if ( l_n > NITEM )
				s_peek_bad++;
			}
		}

	return	NULL;
}

/* Part 4 */
static ITEM	s_x;
static __QUEUE	s_rq [2];
static pthread_barrier_t	s_bar;
static unsigned long	s_race_badsts;
static int	s_race_sts [NTHREAD];

static void *s_race_thread (void *a_arg)
{
int	l_idx = *(int *) a_arg, l_sts;
unsigned	l_count;

	for ( int r = 0; r < NRACE; r++ )
		{
		pthread_barrier_wait(&s_bar);	/* Go		*/

		if ( l_idx & 2 )
			l_sts = $INSQHEAD(&s_rq[l_idx & 1], &s_x, &l_count);
		else	l_sts = $INSQTAIL(&s_rq[l_idx & 1], &s_x, &l_count);

		if ( (l_sts != STS$K_SUCCESS) && (l_sts != UTIL$S_INQUE) )
			__atomic_fetch_add(&s_race_badsts, 1, __ATOMIC_RELAXED);

		s_race_sts[l_idx] = l_sts;	/* Read by main after the barrier	*/

		pthread_barrier_wait(&s_bar);	/* Done		*/
		pthread_barrier_wait(&s_bar);	/* Main checked and reset	*/
		}

	return	NULL;
}

/* Part 5: the entry s_x in the middle of s_rq[0] (s_y, s_x, s_z), s_w on s_rq[1] */
static ITEM	s_y, s_z, s_w;
static unsigned long	s_move_badsts;

static void *s_move_thread (void *a_arg)
{
int	l_idx = *(int *) a_arg, l_sts;
unsigned	l_count;

	for ( int r = 0; r < NRACE; r++ )
		{
		pthread_barrier_wait(&s_bar);	/* Go		*/

		if ( !l_idx )
			l_sts = $REMQENT(&s_rq[0], &s_x, &l_count);
		else	while ( UTIL$S_INQUE == (l_sts = $INSQTAIL(&s_rq[1], &s_x, &l_count)) );

		if ( l_sts != STS$K_SUCCESS )
			__atomic_fetch_add(&s_move_badsts, 1, __ATOMIC_RELAXED);

		pthread_barrier_wait(&s_bar);	/* Done		*/
		pthread_barrier_wait(&s_bar);	/* Main checked and reset	*/
		}

	return	NULL;
}

/* Walk a queue: its chains, the entries' links to it, the counter; mark each entry seen */
static int s_walk (const __QUEUE *a_q, int *a_seen)
{
const ENTRY	*l_e, *l_prev = NULL;
unsigned	l_k = 0;

	for ( l_e = a_q->head; l_e; l_prev = l_e, l_e = l_e->right, l_k++ )
		{
		if ( (l_k > NITEM) || (l_e->left != l_prev) || (l_e->queue != (const void *) a_q) )
			return	0;

		a_seen[((const ITEM *) l_e)->id]++;
		}

	return	(a_q->tail == l_prev) && (a_q->count == l_k) && ($QUECOUNT(a_q) == l_k);
}

int main (void)
{
pthread_t	l_th [NTHREAD], l_peek;
unsigned	l_count;
unsigned long	l_removed = 0, l_visits = 0, l_bad = 0, l_torn = 0, l_badcount = 0;
int	l_seen [NITEM] = {0}, l_ok;

	printf("test_queue_mt: %d threads\n", NTHREAD);

	/* 1. The spin lock over plain data */
	for ( int i = 0; i < NTHREAD; i++ )
		{
		s_res[i].idx = i;
		CHECK(!pthread_create(&l_th[i], NULL, s_lock_thread, &s_res[i]), "pthread_create (lock) %d", i);
		}

	for ( int i = 0; i < NTHREAD; i++ )
		{
		pthread_join(l_th[i], NULL);
		l_bad += s_res[i].badsts;
		l_torn += s_res[i].torn;
		}

	CHECK(s_counter == (unsigned long) NTHREAD * NLOCK, "counter under the lock: %lu, expected %lu", s_counter,
		(unsigned long) NTHREAD * NLOCK);
	CHECK(s_pair_a == s_counter && s_pair_b == s_counter, "pair: %lu/%lu, counter %lu", s_pair_a, s_pair_b, s_counter);
	CHECK(!l_torn, "the pair was seen unequal under the lock %lu times", l_torn);
	CHECK(!l_bad, "$LOCK_LONG failed %lu times", l_bad);
	CHECK(s_lock == 0, "the lock is left taken (%d)", s_lock);

	/* 2. The queues */
	memset(s_res, 0, sizeof(s_res));

	for ( int i = 0; i < NITEM; i++ )
		{
		s_it[i].id = i;
		CHECK(1 & $INSQTAIL(&s_que[i & 1], &s_it[i], &l_count), "load: $INSQTAIL of %d", i);
		}

	CHECK(!pthread_create(&l_peek, NULL, s_peek_thread, NULL), "pthread_create (peek)");

	for ( int i = 0; i < NTHREAD; i++ )
		{
		s_res[i].idx = i;
		CHECK(!pthread_create(&l_th[i], NULL, s_queue_thread, &s_res[i]), "pthread_create (queue) %d", i);
		}

	for ( int i = 0; i < NTHREAD; i++ )
		{
		pthread_join(l_th[i], NULL);
		l_removed += s_res[i].removed;
		l_bad += s_res[i].badsts;
		l_badcount += s_res[i].badcount;
		}

	__atomic_store_n(&s_stop, 1, __ATOMIC_RELAXED);
	pthread_join(l_peek, NULL);

	CHECK(!l_bad, "a queue operation failed %lu times", l_bad);
	CHECK(!l_badcount, "a count out of 0..%d returned %lu times", NITEM, l_badcount);
	CHECK(!s_peek_bad, "$QUECOUNT out of 0..%d %lu times of %lu", NITEM, s_peek_bad, s_peeks);

	l_ok = s_walk(&s_que[0], l_seen);
	CHECK(l_ok, "queue 0: the chains or the counter are inconsistent");
	l_ok = s_walk(&s_que[1], l_seen);
	CHECK(l_ok, "queue 1: the chains or the counter are inconsistent");
	CHECK(s_que[0].count + s_que[1].count == NITEM, "entries on the queues: %u + %u, expected %d",
		s_que[0].count, s_que[1].count, NITEM);

	for ( int i = 0; i < NITEM; i++ )
		{
		CHECK(l_seen[i] == 1, "entry %d is on the queues %d times", i, l_seen[i]);
		l_visits += s_it[i].visits;
		}

	CHECK(l_visits == l_removed, "visits written into the entries: %lu, removals: %lu", l_visits, l_removed);
	CHECK(l_removed > NTHREAD, "the threads moved only %lu entries", l_removed);
	CHECK(s_que[0].lock == 0 && s_que[1].lock == 0, "a queue lock is left taken");

	printf("  %lu removals, %lu $QUECOUNT reads\n", l_removed, s_peeks);

	/* 3. A lock that stays taken: a give-up, not a hang (an alarm ends a run that hangs) */
#ifndef	TSAN
	{
	int	l_held = 1;

	alarm(300);
	CHECK(STS$K_ERROR == $LOCK_LONG(&l_held), "$LOCK_LONG of a lock that stays taken is STS$K_ERROR");
	CHECK(l_held == 1, "...the lock word is left as it was (%d)", l_held);
	alarm(0);
	}
#endif

	/* 4. The same free entry inserted by all threads at once */
	{
	int	l_idx [NTHREAD];
	unsigned long	l_twice = 0, l_none = 0, l_broken = 0;

	unsigned long	l_badmap = 0;

	if ( pthread_barrier_init(&s_bar, NULL, NTHREAD + 1) )
		{
		CHECK(0, "pthread_barrier_init");
		TEST_DONE();
		}

	for ( int i = 0; i < NTHREAD; i++ )
		{
		l_idx[i] = i;
		CHECK(!pthread_create(&l_th[i], NULL, s_race_thread, &l_idx[i]), "pthread_create (race) %d", i);
		}

	for ( int r = 0; r < NRACE; r++ )
		{
		pthread_barrier_wait(&s_bar);
		pthread_barrier_wait(&s_bar);

		switch ( s_rq[0].count + s_rq[1].count )
			{
			case 0:	l_none++; break;
			case 1:	break;
			default: l_twice++; break;
			}

		for ( int q = 0; q < 2; q++ )
			if ( s_rq[q].count == 1 && (s_rq[q].head != &s_x.e || s_rq[q].tail != &s_x.e || s_x.e.queue != &s_rq[q]
				|| s_x.e.left || s_x.e.right) )
				l_broken++;

		/* The threads of the queue with the entry: SUCCESS, the two others: INQUE */
		for ( int i = 0; i < NTHREAD; i++ )
			if ( s_race_sts[i] != ((s_x.e.queue == &s_rq[i & 1]) ? STS$K_SUCCESS : UTIL$S_INQUE) )
				{
				l_badmap++;
				break;
				}

		memset(&s_rq, 0, sizeof(s_rq));
		memset(&s_x.e, 0, sizeof(s_x.e));

		pthread_barrier_wait(&s_bar);
		}

	for ( int i = 0; i < NTHREAD; i++ )
		pthread_join(l_th[i], NULL);

	pthread_barrier_destroy(&s_bar);

	CHECK(!l_twice, "the same entry was linked into the queues more than once in %lu rounds of %d", l_twice, NRACE);
	CHECK(!l_none, "the entry was on no queue in %lu rounds", l_none);
	CHECK(!l_broken, "the queue with the entry is inconsistent in %lu rounds", l_broken);
	CHECK(!s_race_badsts, "an insertion returned neither SUCCESS nor INQUE %lu times", s_race_badsts);
	CHECK(!l_badmap, "the statuses of the threads did not match the queue that got the entry in %lu rounds", l_badmap);
	}

	/* 5. An entry taken off one queue while the other threads insert it into another */
	{
	int	l_idx [NTHREAD];
	unsigned	l_count;
	unsigned long	l_bad = 0;

	if ( pthread_barrier_init(&s_bar, NULL, NTHREAD + 1) )
		{
		CHECK(0, "pthread_barrier_init (move)");
		TEST_DONE();
		}

	memset(&s_rq, 0, sizeof(s_rq));
	memset(&s_x.e, 0, sizeof(s_x.e));

	for ( int i = 0; i < NTHREAD; i++ )
		{
		l_idx[i] = i;
		CHECK(!pthread_create(&l_th[i], NULL, s_move_thread, &l_idx[i]), "pthread_create (move) %d", i);
		}

	for ( int r = 0; r < NRACE; r++ )
		{
		$INSQTAIL(&s_rq[0], &s_y, &l_count);	/* Set up before "Go": s_y, s_x, s_z on 0, s_w on 1	*/
		$INSQTAIL(&s_rq[0], &s_x, &l_count);
		$INSQTAIL(&s_rq[0], &s_z, &l_count);
		$INSQTAIL(&s_rq[1], &s_w, &l_count);

		pthread_barrier_wait(&s_bar);
		pthread_barrier_wait(&s_bar);

		if ( s_rq[0].count != 2 || s_rq[0].head != &s_y.e || s_rq[0].tail != &s_z.e
			|| s_y.e.right != &s_z.e || s_z.e.left != &s_y.e || s_y.e.left || s_z.e.right
			|| s_rq[1].count != 2 || s_rq[1].head != &s_w.e || s_rq[1].tail != &s_x.e
			|| s_w.e.right != &s_x.e || s_x.e.left != &s_w.e || s_x.e.right || s_w.e.left
			|| s_x.e.queue != &s_rq[1] )
			l_bad++;

		memset(&s_rq, 0, sizeof(s_rq));
		memset(&s_x.e, 0, sizeof(s_x.e));
		memset(&s_y.e, 0, sizeof(s_y.e));
		memset(&s_z.e, 0, sizeof(s_z.e));
		memset(&s_w.e, 0, sizeof(s_w.e));

		pthread_barrier_wait(&s_bar);
		}

	for ( int i = 0; i < NTHREAD; i++ )
		pthread_join(l_th[i], NULL);

	pthread_barrier_destroy(&s_bar);

	CHECK(!l_bad, "the entry moved between the queues is not on the second one alone, or a chain is broken, in %lu rounds of %d", l_bad, NRACE);
	CHECK(!s_move_badsts, "a removal or insertion of the moved entry failed %lu times", s_move_badsts);
	}

	TEST_DONE();
}

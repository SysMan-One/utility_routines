/*
**++
**  FACILITY:  StarLet - regression tests
**
**  MODULE:  tests/cli_nomem.c
**
**  ABSTRACT:  The allocation sweep of the CLI parser over the command lines of the CLI tests.  A CLI test built with
**	-include tests/cli_nomem.h calls __nomem$cli_parse() for each __cli$parse(): the command line (the verb table, the
**	options, a copy of argv) is recorded, and the real __cli$parse() gives the test its result as before.  When the
**	test exits (atexit), each recorded line is parsed again: once as it is, for the reference result, then once for
**	every allocation N the parse makes, with the N-th allocation failing (tests/nomem.c) - that one alone, and that
**	one with every later one.  Each such parse must either fail (low bit clear, *clictx NULL) or succeed with the
**	same context as the reference: the same verbs and items, the same values and states.  A success with a
**	half-built context, an error that turns into a success or into the help status STS$K_WARN, or a context left
**	behind by a failure is a violation; the test then exits with 1.  Under LeakSanitizer a failure path that leaks
**	fails the test too.  The log of the sweep goes to /dev/null.
**
**  AUTHORS:  StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)
**
**  CREATION DATE:  29-NOV-2026
**
**  MODIFICATION HISTORY:
**
**	29-NOV-2026	RRL	X.01-00 : Initial version (TheWorks todo of 29-NOV-2026: an allocation failure in the CLI parsing
**				printed %CLI_RTNS-E Insufficient memory, but the parse succeeded).
**
**--
*/

#define	__MODULE__	"CLINOMEM"
#define	__IDENT__	"X.01-00"
#define	__REV__		"1.0.0"

#include	<fcntl.h>
#include	<stdio.h>
#include	<stdlib.h>
#include	<string.h>
#include	<unistd.h>

#include	"utility_routines.h"
#include	"cli_routines.h"
#include	"nomem.h"

#define	CLINOMEM$K_MAXLINES	256		/* Command lines recorded at most			*/
#define	CLINOMEM$K_MAXRUNS	100000		/* A sweep that does not end by itself: a fault		*/

typedef	struct	cli_line_t	{
	CLI_VERB *	verbs;
	int		opts,
			argc;
	char **		argv;
} CLI_LINE;

static	CLI_LINE	s_lines [CLINOMEM$K_MAXLINES];
static	int		s_nlines, s_lost;

/* Two item lists are the same: the same items in the same order, with the same values and states */
static	int	s_clinomem$sameitems	(
	const	CLI_ITEM *	a_1,
	const	CLI_ITEM *	a_2
			)
{
	for ( ; a_1 && a_2; a_1 = a_1->next, a_2 = a_2->next )
		if ( (a_1->type != a_2->type) || (a_1->state != a_2->state) || (a_1->verb != a_2->verb)
			|| (a_1->val.len != a_2->val.len) || memcmp(a_1->val.sts, a_2->val.sts, a_1->val.len) )
			return	0;

	return	!a_1 && !a_2;
}

static	void	s_clinomem$show	(
	const	CLI_LINE *	a_line
			)
{
	printf("  command line:");

	for ( int i = 0; i < a_line->argc; i++ )
		printf(" '%s'", a_line->argv[i] ? a_line->argv[i] : "(NULL)");

	printf(" (opts %#x)\n", (unsigned) a_line->opts);
}

/* Sweep one command line; returns the number of violations, adds the parses made to *a_runs */
static	int	s_clinomem$sweep	(
	const	CLI_LINE *	a_line,
		unsigned long *	a_runs
			)
{
CLI_CTX		*l_ref = NULL, *l_ctx;
int		l_refsts, l_sts, l_hit, l_bad = 0, l_why;
const char *	l_whytxt[] = { "", "success with no context", "an error turned into a success",
				"success with a half-built context", "help status (WARN) instead of an error",
				"a failure left a context behind" };

	l_refsts = __cli$parse(a_line->verbs, a_line->opts, a_line->argc, a_line->argv, (void **) &l_ref);

	for ( int l_from = 0; l_from < 2; l_from++ )
		for ( unsigned long l_n = 1; l_n <= CLINOMEM$K_MAXRUNS; l_n++ )
			{
			l_ctx	= NULL;
			__nomem$arm(l_n, l_from);
			l_sts	= __cli$parse(a_line->verbs, a_line->opts, a_line->argc, a_line->argv, (void **) &l_ctx);
			__nomem$disarm(&l_hit);
			(*a_runs)++;

			l_why	= 0;

			if ( 1 & l_sts )
				{
				if ( !l_ctx )
					l_why = 1;
				else if ( !(1 & l_refsts) )
					l_why = 2;
				else if ( !s_clinomem$sameitems(l_ctx->vlist, l_ref->vlist)
					|| !s_clinomem$sameitems(l_ctx->avlist, l_ref->avlist) )
					l_why = 3;
				}
			else	{
				if ( (l_sts == STS$K_WARN) && (l_refsts != STS$K_WARN) )
					l_why = 4;
				else if ( l_ctx )
					l_why = 5;
				}

			if ( l_why )
				{
				l_bad++;
				printf("  FAIL: allocation %lu%s failing: %s, status %#x (reference %#x)\n",
					l_n, l_from ? " and later" : "", l_whytxt[l_why], (unsigned) l_sts, (unsigned) l_refsts);
				s_clinomem$show(a_line);
				}

			__cli$cleanup(l_ctx);

			/* A parse of a line with a word makes one allocation at least (the context): none counted -
			** the allocator is not replaced for the parser, and the sweep would prove nothing
			*/
			if ( !l_hit && (l_n == 1) && !l_from && (a_line->argc > 0) )
				{
				l_bad++;
				printf("  FAIL: no allocation of the parse was failed: the sweep cannot see the parser's allocations\n");
				s_clinomem$show(a_line);
				}

			if ( !l_hit )
				break;			/* Every allocation of this parse has been failed once	*/
			}

	__cli$cleanup(l_ref);

	return	l_bad;
}

static	void	s_clinomem$atexit	(void)
{
int		l_bad = 0, l_null;
unsigned long	l_runs = 0;

	fflush(stdout);

	if ( 0 <= (l_null = open("/dev/null", O_WRONLY | O_CLOEXEC)) )
		__util$setlogfd(l_null);

	if ( !__nomem$active() )
		{
		printf("  FAIL: the allocator is not replaced (a static image?): nothing can be injected\n");
		l_bad++;
		}

	for ( int i = 0; __nomem$active() && (i < s_nlines); i++ )
		{
		l_bad += s_clinomem$sweep(&s_lines[i], &l_runs);

		for ( int j = 0; j < s_lines[i].argc; j++ )
			free(s_lines[i].argv[j]);

		free(s_lines[i].argv);
		}

	if ( s_lost )
		{
		printf("  FAIL: %d command line(s) not recorded (no memory or more than %d)\n", s_lost, CLINOMEM$K_MAXLINES);
		l_bad++;
		}

	printf("== allocation sweep: %d command lines, %lu parses, %d violations ==\n", s_nlines, l_runs, l_bad);
	fflush(stdout);

	if ( l_bad )
		_exit(1);
}

int	__nomem$cli_parse	(
		CLI_VERB *	a_verbs,
		int		a_opts,
		int		a_argc,
		char **		a_argv,
		void **		a_clictx
			)
{
CLI_LINE *	l_line;
int		l_ok = 1;

	if ( !s_nlines && !s_lost )
		atexit(s_clinomem$atexit);

	if ( s_nlines >= CLINOMEM$K_MAXLINES )
		s_lost++;
	else	{
		l_line		= &s_lines[s_nlines];
		l_line->verbs	= a_verbs;
		l_line->opts	= a_opts;
		l_line->argc	= (a_argv && (a_argc > 0)) ? a_argc : 0;
		l_line->argv	= calloc((size_t) l_line->argc + 1, sizeof(char *));

		for ( int i = 0; l_line->argv && (i < l_line->argc); i++ )
			if ( a_argv[i] && !(l_line->argv[i] = strdup(a_argv[i])) )
				l_ok = 0;

		if ( l_line->argv && l_ok )
			s_nlines++;
		else	{
			for ( int i = 0; l_line->argv && (i < l_line->argc); i++ )
				free(l_line->argv[i]);

			free(l_line->argv);
			s_lost++;
			}
		}

	return	__cli$parse(a_verbs, a_opts, a_argc, a_argv, a_clictx);
}

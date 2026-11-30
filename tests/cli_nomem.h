/*
**++
**  FACILITY:  StarLet - regression tests
**
**  MODULE:  tests/cli_nomem.h
**
**  ABSTRACT:  Forced (-include) into a CLI test built as its allocation sweep variant (test_<name>_nomem): every
**	__cli$parse() of the test goes to __nomem$cli_parse() of tests/cli_nomem.c, which records the command line,
**	then calls the real __cli$parse().  The recorded lines are swept with failing allocations when the test exits.
**	Nothing is included here, so the test's own __MODULE__ and headers come as they did.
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
#ifndef	__CLI_NOMEM_H__
#define	__CLI_NOMEM_H__	1

struct	__cli__verb__;

int	__nomem$cli_parse	(struct __cli__verb__ *a_verbs, int a_opts, int a_argc, char **a_argv, void **a_clictx);

#define	__cli$parse	__nomem$cli_parse

#endif	/* __CLI_NOMEM_H__ */

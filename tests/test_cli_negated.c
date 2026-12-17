/*
**++
**  FACILITY:  utility_routines - regression tests
**
**  ABSTRACT:  A negated qualifier (/NO<name>, --no<name>) in a parameter's place (TheWorks 50-23).  The positional
**	scan of __cli$parse_params() stopped at a token that names a qualifier, but tried the affirmative name only:
**	"SET LLDP /NOSYSTEM_NAME" (the parameters optional) gave "Unrecognized qualifier", and before a FILE or
**	DEVICE parameter "EDIT /NOCSV" took "/NOCSV" for a path.  The cases: /NO... first, in the middle, at the end,
**	with and without parameters; value qualifiers and "last wins"; abbreviations; a qualifier whose own name
**	begins with NO (/NODE is not a negated /DE...); a non-negatable qualifier given with /NO (still refused);
**	an ambiguous negated abbreviation; required parameters; a sub-verb; the GNU form --no<name>; a FILE and a DEVICE
**	parameter, and the price of the fix: a one-component root path "/no<prefix of a negatable qualifier>" ("/notes"
**	with /[NO]TEST) is that qualifier negated, "/notes/a.txt", "./notes" and "//notes" stay paths.
**
**  MODULE:  test_cli_negated.c
**--
*/
#define __MODULE__ "NEGQ$"

#include <string.h>
#include "test_harness.h"
#include "utility_routines.h"
#include "cli_routines.h"

/* SET LLDP [port] [chassis] /[NO]SYSTEM_NAME=s /[NO]MTU=n /[NO]DETAIL /NODE=s /LOG /[NO]VERBOSE /[NO]VERSION */
static CLI_PQDESC s_lldp_params [] = {
	{ .name={$ASCINI("port")},    .type=CLI$K_QSTRING, .pn=CLI$K_P1 },
	{ .name={$ASCINI("chassis")}, .type=CLI$K_QSTRING, .pn=CLI$K_P2 },
	{ .name={0} }
};
static CLI_PQDESC s_lldp_quals [] = {
	{ .name={$ASCINI("system_name")}, .type=CLI$K_QSTRING, .pn=CLI$K_QUAL, .flag=CLI$M_NEGATABLE },
	{ .name={$ASCINI("mtu")},         .type=CLI$K_NUM,     .pn=CLI$K_QUAL, .flag=CLI$M_NEGATABLE },
	{ .name={$ASCINI("detail")},      .type=CLI$K_OPT,     .pn=CLI$K_QUAL, .flag=CLI$M_NEGATABLE },
	{ .name={$ASCINI("node")},        .type=CLI$K_QSTRING, .pn=CLI$K_QUAL },
	{ .name={$ASCINI("log")},         .type=CLI$K_OPT,     .pn=CLI$K_QUAL },
	{ .name={$ASCINI("verbose")},     .type=CLI$K_OPT,     .pn=CLI$K_QUAL, .flag=CLI$M_NEGATABLE },
	{ .name={$ASCINI("version")},     .type=CLI$K_OPT,     .pn=CLI$K_QUAL, .flag=CLI$M_NEGATABLE },
	{ .name={0} }
};
#define	Q_SYSNAME	(&s_lldp_quals[0])
#define	Q_MTU		(&s_lldp_quals[1])
#define	Q_DETAIL	(&s_lldp_quals[2])
#define	Q_NODE		(&s_lldp_quals[3])
#define	Q_LOG		(&s_lldp_quals[4])
#define	Q_VERBOSE	(&s_lldp_quals[5])

static CLI_VERB s_set_subs [] = {
	{ .name={$ASCINI("lldp")}, .params=s_lldp_params, .quals=s_lldp_quals },
	{ .name={0} }
};

/* EDIT [file] /[NO]CSV /[NO]TEST - a FILE parameter takes an unknown "/name" as a path */
static CLI_PQDESC s_edit_params [] = {
	{ .name={$ASCINI("file")}, .type=CLI$K_FILE, .pn=CLI$K_P1 },
	{ .name={0} }
};
static CLI_PQDESC s_edit_quals [] = {
	{ .name={$ASCINI("csv")},  .type=CLI$K_OPT, .pn=CLI$K_QUAL, .flag=CLI$M_NEGATABLE },
	{ .name={$ASCINI("test")}, .type=CLI$K_OPT, .pn=CLI$K_QUAL, .flag=CLI$M_NEGATABLE },
	{ .name={0} }
};

/* MOUNT [device] /[NO]TEST - a DEVICE parameter: the value must exist (stat() of /dev/<name> or of /dev/...) */
static CLI_PQDESC s_mount_params [] = {
	{ .name={$ASCINI("device")}, .type=CLI$K_DEVICE, .pn=CLI$K_P1 },
	{ .name={0} }
};
static CLI_PQDESC s_mount_quals [] = {
	{ .name={$ASCINI("test")}, .type=CLI$K_OPT, .pn=CLI$K_QUAL, .flag=CLI$M_NEGATABLE },
	{ .name={0} }
};

/* COPY from to /[NO]CONFIRM - required parameters */
static CLI_PQDESC s_copy_params [] = {
	{ .name={$ASCINI("from")}, .type=CLI$K_QSTRING, .pn=CLI$K_P1, .flag=CLI$M_REQUIRED },
	{ .name={$ASCINI("to")},   .type=CLI$K_QSTRING, .pn=CLI$K_P2, .flag=CLI$M_REQUIRED },
	{ .name={0} }
};
static CLI_PQDESC s_copy_quals [] = {
	{ .name={$ASCINI("confirm")}, .type=CLI$K_OPT, .pn=CLI$K_QUAL, .flag=CLI$M_NEGATABLE },
	{ .name={0} }
};

static CLI_VERB s_cmds [] = {
	{ .name={$ASCINI("set")},  .next=s_set_subs },
	{ .name={$ASCINI("edit")}, .params=s_edit_params, .quals=s_edit_quals },
	{ .name={$ASCINI("copy")}, .params=s_copy_params, .quals=s_copy_quals },
	{ .name={$ASCINI("mount")}, .params=s_mount_params, .quals=s_mount_quals },
	{ .name={0} }
};

static int asc_eq (ASC *a_asc, const char *a_str)
{
	return	(a_asc->len == (int) strlen(a_str)) && (0 == memcmp(a_asc->sts, a_str, a_asc->len));
}

/* Parse argv; 1 if the parse succeeded */
static int s_parse (int a_argc, char **a_argv, void **a_ctx)
{
	*a_ctx = NULL;
	return	1 & __cli$parse(s_cmds, CLI$M_OPSIGNAL, a_argc, a_argv, a_ctx);
}

/* State of a qualifier: 0 absent, 1 present, 2 present and negated */
static int s_state (void *a_ctx, CLI_PQDESC *a_q)
{
	unsigned l_st = 0;

	if ( !(1 & __cli$present(a_ctx, a_q, &l_st)) )
		return	0;

	return	(l_st & CLI$M_NEGATED) ? 2 : 1;
}

static int s_value (void *a_ctx, CLI_PQDESC *a_pq, const char *a_val)
{
	ASC	l_v;

	return	(1 & __cli$get_value(a_ctx, a_pq, &l_v)) && asc_eq(&l_v, a_val);
}

#define	ARGC(a)	((int) (sizeof(a) / sizeof(a[0])))

int main (void)
{
	void	*l_ctx;

	printf("== cli negated qualifier in a parameter's place (TheWorks 50-23) ==\n");

	/* The failing input of swd: /NO... first after the verb, the parameters optional */
	{
	char *l_a[] = { "set", "lldp", "/nosystem_name" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx), "'set lldp /nosystem_name' must parse");
	CHECK( 2 == s_state(l_ctx, Q_SYSNAME), "/nosystem_name must be present and negated");
	CHECK( !(1 & __cli$present(l_ctx, &s_lldp_params[0], NULL)), "P1 must stay absent");
	__cli$cleanup(l_ctx);
	}

	/* Upper case, an abbreviation of the negated name, the GNU form */
	{
	char *l_a[] = { "SET", "LLDP", "/NOSYS" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx) && (2 == s_state(l_ctx, Q_SYSNAME)), "'/NOSYS' must be a negated /SYSTEM_NAME");
	__cli$cleanup(l_ctx);
	}
	{
	char *l_a[] = { "set", "lldp", "--nosystem_name" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx) && (2 == s_state(l_ctx, Q_SYSNAME)), "'--nosystem_name' must be a negated qualifier");
	__cli$cleanup(l_ctx);
	}

	/* /NO... first, more qualifiers after it */
	{
	char *l_a[] = { "set", "lldp", "/nomtu", "/system_name=sw1", "/nodetail" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx), "'set lldp /nomtu /system_name=sw1 /nodetail' must parse");
	CHECK( 2 == s_state(l_ctx, Q_MTU), "/nomtu must be negated");
	CHECK( (1 == s_state(l_ctx, Q_SYSNAME)) && s_value(l_ctx, Q_SYSNAME, "sw1"), "/system_name=sw1 must be kept");
	CHECK( 2 == s_state(l_ctx, Q_DETAIL), "/nodetail must be negated");
	__cli$cleanup(l_ctx);
	}

	/* An affirmative value qualifier first, a negated one after */
	{
	char *l_a[] = { "set", "lldp", "/mtu=1500", "/nosystem_name" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx), "'set lldp /mtu=1500 /nosystem_name' must parse");
	CHECK( (1 == s_state(l_ctx, Q_MTU)) && s_value(l_ctx, Q_MTU, "1500"), "/mtu=1500 must be kept");
	CHECK( 2 == s_state(l_ctx, Q_SYSNAME), "/nosystem_name must be negated");
	__cli$cleanup(l_ctx);
	}

	/* "Last wins" with the negated form in the parameter's place */
	{
	char *l_a[] = { "set", "lldp", "/nomtu", "/mtu=9000" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx) && (1 == s_state(l_ctx, Q_MTU)), "'/nomtu /mtu=9000': the affirmative wins");
	__cli$cleanup(l_ctx);
	}
	{
	char *l_a[] = { "set", "lldp", "/mtu=9000", "/nomtu" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx) && (2 == s_state(l_ctx, Q_MTU)), "'/mtu=9000 /nomtu': the negation wins");
	__cli$cleanup(l_ctx);
	}

	/* In the middle: after P1, in the place of P2 */
	{
	char *l_a[] = { "set", "lldp", "eth0", "/nomtu", "/detail" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx), "'set lldp eth0 /nomtu /detail' must parse");
	CHECK( s_value(l_ctx, &s_lldp_params[0], "eth0"), "P1 must be eth0");
	CHECK( !(1 & __cli$present(l_ctx, &s_lldp_params[1], NULL)), "P2 must stay absent");
	CHECK( (2 == s_state(l_ctx, Q_MTU)) && (1 == s_state(l_ctx, Q_DETAIL)), "/nomtu negated, /detail affirmative");
	__cli$cleanup(l_ctx);
	}

	/* At the end, after every parameter (this place worked before as well) */
	{
	char *l_a[] = { "set", "lldp", "eth0", "ch1", "/nodetail" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx), "'set lldp eth0 ch1 /nodetail' must parse");
	CHECK( s_value(l_ctx, &s_lldp_params[1], "ch1") && (2 == s_state(l_ctx, Q_DETAIL)), "P2 ch1 and a negated /detail");
	__cli$cleanup(l_ctx);
	}

	/* A parameter after a qualifier is surplus - the parameters come first, as for an affirmative qualifier */
	{
	char *l_a[] = { "set", "lldp", "/detail", "eth0" };
	char *l_b[] = { "set", "lldp", "/nodetail", "eth0" };
	CHECK( !s_parse(ARGC(l_a), l_a, &l_ctx), "'set lldp /detail eth0' must be refused (surplus token)");
	__cli$cleanup(l_ctx);
	CHECK( !s_parse(ARGC(l_b), l_b, &l_ctx), "'set lldp /nodetail eth0' must be refused the same way");
	__cli$cleanup(l_ctx);
	}

	/* A qualifier whose own name begins with NO: /NODE is NODE, not a negated /DE(TAIL) */
	{
	char *l_a[] = { "set", "lldp", "/node=n1" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx), "'set lldp /node=n1' must parse");
	CHECK( (1 == s_state(l_ctx, Q_NODE)) && s_value(l_ctx, Q_NODE, "n1"), "/node=n1 must be NODE");
	CHECK( 0 == s_state(l_ctx, Q_DETAIL), "/node must not touch /detail");
	__cli$cleanup(l_ctx);
	}
	{
	char *l_a[] = { "set", "lldp", "/nod=n2" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx) && s_value(l_ctx, Q_NODE, "n2") && !s_state(l_ctx, Q_DETAIL),
		"'/nod' must be an abbreviation of NODE (the affirmative name first)");
	__cli$cleanup(l_ctx);
	}
	{
	char *l_a[] = { "set", "lldp", "/nodet" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx) && (2 == s_state(l_ctx, Q_DETAIL)) && !s_state(l_ctx, Q_NODE),
		"'/nodet' (no qualifier NODET) must be a negated /DETAIL");
	__cli$cleanup(l_ctx);
	}
	{
	char *l_a[] = { "set", "lldp", "eth0", "/node=n3", "/nodetail" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx) && s_value(l_ctx, Q_NODE, "n3") && (2 == s_state(l_ctx, Q_DETAIL)),
		"'eth0 /node=n3 /nodetail' - NODE and a negated DETAIL");
	__cli$cleanup(l_ctx);
	}

	/* A non-negatable qualifier given with /NO is refused - in a parameter's place and after the parameters */
	{
	char *l_a[] = { "set", "lldp", "/nolog" };
	char *l_b[] = { "set", "lldp", "eth0", "ch1", "/nolog" };
	char *l_c[] = { "set", "lldp", "/nonode=x" };
	CHECK( !s_parse(ARGC(l_a), l_a, &l_ctx), "'set lldp /nolog' must be refused (LOG is not negatable)");
	__cli$cleanup(l_ctx);
	CHECK( !s_parse(ARGC(l_b), l_b, &l_ctx), "'set lldp eth0 ch1 /nolog' must be refused");
	__cli$cleanup(l_ctx);
	CHECK( !s_parse(ARGC(l_c), l_c, &l_ctx), "'set lldp /nonode=x' must be refused (NODE is not negatable)");
	__cli$cleanup(l_ctx);
	}

	/* An unknown /NO... and an ambiguous negated abbreviation are refused */
	{
	char *l_a[] = { "set", "lldp", "/nofoo" };
	char *l_b[] = { "set", "lldp", "/nover" };		/* VERBOSE or VERSION */
	CHECK( !s_parse(ARGC(l_a), l_a, &l_ctx), "'set lldp /nofoo' must be refused");
	__cli$cleanup(l_ctx);
	CHECK( !s_parse(ARGC(l_b), l_b, &l_ctx), "'set lldp /nover' must be refused (ambiguous)");
	__cli$cleanup(l_ctx);
	}
	{
	char *l_a[] = { "set", "lldp", "/no" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx) && (1 == s_state(l_ctx, Q_NODE)), "'/no' must be an abbreviation of NODE, not a negation");
	__cli$cleanup(l_ctx);
	}
	{
	char *l_a[] = { "set", "lldp", "/noverb" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx) && (2 == s_state(l_ctx, Q_VERBOSE)), "'/noverb' must be a negated /VERBOSE");
	__cli$cleanup(l_ctx);
	}

	/* A FILE parameter: a negated qualifier is not taken for a path; an unknown "/name" still is */
	{
	char *l_a[] = { "edit", "/nocsv" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx), "'edit /nocsv' must parse");
	CHECK( 2 == s_state(l_ctx, &s_edit_quals[0]), "/nocsv must be a negated /CSV");
	CHECK( !(1 & __cli$present(l_ctx, &s_edit_params[0], NULL)), "the file parameter must stay absent");
	__cli$cleanup(l_ctx);
	}
	{
	char *l_a[] = { "edit", "/notes.txt", "/nocsv" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx), "'edit /notes.txt /nocsv' must parse");
	CHECK( s_value(l_ctx, &s_edit_params[0], "/notes.txt") && (2 == s_state(l_ctx, &s_edit_quals[0])),
		"/notes.txt (no qualifier NOTES.TXT) is the path, /nocsv the negated qualifier");
	__cli$cleanup(l_ctx);
	}

	/* The price of the fix, pinned: before a FILE/DEVICE parameter a one-component root path "/no<prefix of a negatable
	** qualifier>" is that qualifier negated now ("/notes" with /[NO]TEST); a further "/" or another spelling keeps it a path
	*/
	{
	char *l_a[] = { "edit", "/notes" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx), "'edit /notes' must parse");
	CHECK( (2 == s_state(l_ctx, &s_edit_quals[1])) && !(1 & __cli$present(l_ctx, &s_edit_params[0], NULL)),
		"'/notes' with /[NO]TEST declared is a negated /TEST, not the file");
	__cli$cleanup(l_ctx);
	}
	{
	char *l_a[] = { "edit", "/notes/a.txt" };
	char *l_b[] = { "edit", "./notes" };
	char *l_c[] = { "edit", "//notes" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx) && s_value(l_ctx, &s_edit_params[0], "/notes/a.txt") && !s_state(l_ctx, &s_edit_quals[1]),
		"'/notes/a.txt' must stay the file path");
	__cli$cleanup(l_ctx);
	CHECK( s_parse(ARGC(l_b), l_b, &l_ctx) && s_value(l_ctx, &s_edit_params[0], "./notes") && !s_state(l_ctx, &s_edit_quals[1]),
		"'./notes' must stay the file path");
	__cli$cleanup(l_ctx);
	CHECK( s_parse(ARGC(l_c), l_c, &l_ctx) && s_value(l_ctx, &s_edit_params[0], "//notes") && !s_state(l_ctx, &s_edit_quals[1]),
		"'//notes' must stay the file path");
	__cli$cleanup(l_ctx);
	}

	/* A DEVICE parameter: a negated qualifier in its place is the qualifier, the device stays absent */
	{
	char *l_a[] = { "mount", "/notest" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx), "'mount /notest' must parse");
	CHECK( (2 == s_state(l_ctx, &s_mount_quals[0])) && !(1 & __cli$present(l_ctx, &s_mount_params[0], NULL)),
		"/notest must be a negated /TEST, the device absent");
	__cli$cleanup(l_ctx);
	}
#ifndef	_WIN32
	{
	char *l_a[] = { "mount", "/dev/null", "/notest" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx), "'mount /dev/null /notest' must parse");
	CHECK( s_value(l_ctx, &s_mount_params[0], "/dev/null") && (2 == s_state(l_ctx, &s_mount_quals[0])),
		"/dev/null is the device, /notest the negated qualifier");
	__cli$cleanup(l_ctx);
	}
#endif

	/* Required parameters: a negated qualifier in a parameter's place does not stand in for it */
	{
	char *l_a[] = { "copy", "a", "b", "/noconfirm" };
	char *l_b[] = { "copy", "a", "/noconfirm" };
	char *l_c[] = { "copy", "/noconfirm", "a", "b" };
	CHECK( s_parse(ARGC(l_a), l_a, &l_ctx) && (2 == s_state(l_ctx, &s_copy_quals[0])), "'copy a b /noconfirm' must parse");
	__cli$cleanup(l_ctx);
	CHECK( !s_parse(ARGC(l_b), l_b, &l_ctx), "'copy a /noconfirm' must be refused (P2 missing)");
	__cli$cleanup(l_ctx);
	CHECK( !s_parse(ARGC(l_c), l_c, &l_ctx), "'copy /noconfirm a b' must be refused (P1 missing)");
	__cli$cleanup(l_ctx);
	}

	TEST_DONE();
}

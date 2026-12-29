#+++
#       DESCRIPTION: Uitility Routines --- a set of routines for plain C coders
#
#       AUTHOR: Ruslan R. Laishev
#
#       CREATION DATE:  8-MAR-2024
#
#       MODIFICATION HISTORY:
#
#		24-MAR-2026	RRL	Added "__MAIN_FOR_DEBUG__" for debug and developing purpose;
#					usage: cmake ... -D__MAIN_FOR_DEBUG__=1
#
#		01-AUG-2026	RRL	The installation and the packaging rules apply to a top-level build
#					only. A consumer that add_subdirectory()es this set got its CPack
#					configuration written into ITS build directory, so a 'cpack' there
#					produced a package named StarLet rather than the consumer's own.
#
#		01-AUG-2026	RRL	Made the set installable as a CMake package: install(TARGETS EXPORT),
#					public headers, and a StarLet:: package config. Consumers now use
#					find_package(StarLet) + StarLet::starlet, with no add_subdirectory()/
#					FetchContent(). CPack enabled for binary/source packages.
#
#		 7-AUG-2026	RRL	Package VERSION -> 1.1.0. This project() version is the single delivery
#					number - independent of the per-module __IDENT__ - and is bumped on
#					every delivery that changes any module, so the tarball name (and the
#					CPack/StarLetConfigVersion) identify the delivery without a diff.
#
#		 7-AUG-2026	RRL	VERSION -> 1.1.1. Bilingual manuals brought up to date: putmsg_fao /
#					PUTMSG_FAO, and the CLI command syntax (sub-verbs, /name or --name
#					qualifiers, positional/qualifier ordering, /-paths, the unrecognized-token
#					error, and the /HELP, -h, --help forms).
#
#		 7-AUG-2026	RRL	VERSION -> 1.2.0. Message lookup made severity-independent (s_msgcmp by
#					message number): one catalogue record may be signalled at different
#					severities. Manual notes the behaviour.
#
#		 7-AUG-2026	RRL	VERSION -> 1.2.1. s_msgcmp() compares facility then message number; a found
#					record is prefixed with the caller's severity (%<S>-). Manual updated.
#
#		 7-AUG-2026	RRL	VERSION -> 1.2.2. facname field restored in EMSG_RECORD_DESC; a signalled
#					record is now framed %<facility>-<S>-<text>. Manual updated.
#
#		 7-AUG-2026	RRL	VERSION -> 1.3.0. FAO address directives added: !%M (MAC), !%I (IPv4),
#					!%6 (IPv6), !%U (UUID) - see the starlet.c FAO header and test_fao_addr.
#
#		13-AUG-2026	RRL	VERSION -> 1.4.0. The !%6 directive now emits the RFC 5952 canonical
#					IPv6 form (:: compression, leftmost run on a tie). The bilingual manuals
#					gained Appendix A - the FAO Directives Reference (pages 39-40).
#
#		13-AUG-2026	RRL	VERSION -> 1.4.1. The log-record prefix is rendered by the cached
#					the prefix helper (byte-identical, ~4x faster end-to-end logging:
#					putmsg_fao 1153 -> 259 ns, LOG 1216 -> 302 ns). test_log_prefix added.
#
#		13-AUG-2026	RRL	VERSION -> 1.4.2. !%6 shows an IPv4-mapped address in the RFC 5952
#					mixed notation (::ffff:a.b.c.d), byte-identical to inet_ntop - the
#					parity is pinned by test_fao_addr. starlet __REV__ re-synced. Appendix A
#					refreshed.
#
#		14-AUG-2026	RRL	VERSION -> 1.4.3. project() now says LANGUAGES C: without it CMake
#					enables C and CXX by default and the configure fails on a host with no
#					C++ compiler ("No CMAKE_CXX_COMPILER could be found") - the library is
#					pure C and never needed one.
#
#		14-AUG-2026	RRL	VERSION -> 1.4.4. The ident rule is codified: __IDENT__ Xaa-bbECOc maps
#					to __REV__ aa.bb.c (a functional change bumps bb and clears the ECO; a
#					small fix appends ECOc). Two strays brought in line as ECOs: cli_routines
#					X.00-16ECO1 (__REV__ 0.02.0 -> 0.16.1), avproto X.94-11ECO1 (__REV__ was
#					absent -> 94.11.1).
#
#		14-AUG-2026	RRL	VERSION -> 1.4.5. House rules applied across the package: the author
#					line is "StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)" in
#					every module, history entries are marked RRL, and the delivery archive
#					is named <package>-<ident>.tar.gz (StarLet-1.4.5.tar.gz).
#
#		14-AUG-2026	RRL	VERSION -> 1.4.6. pattern_match() is iterative now: the hostile
#					multi-star pattern went from 8.6 s to 318 ns, typical matches 1.6-3.6x
#					faster; 500k-case fuzz against the old matcher agrees. test_pattern_match
#					added.
#
#		14-AUG-2026	RRL	VERSION -> 1.4.7. CI gained the musl job: CMake/CTest with musl-gcc
#					(-Werror) plus the standalone suite statically linked against musl, so
#					the musl compatibility verified by hand cannot creep away unnoticed.
#
#		14-AUG-2026	RRL	VERSION -> 1.4.8. The session's eight routines audited against the
#					routine-body template and the seven strays brought in line (ECOs:
#					utility V.01-26ECO1, starlet X.01-15ECO1). Legacy layout untouched.
#
#		29-AUG-2026	RRL	VERSION -> 1.5.0. LOG_FAO added: a LOG whose body is an FAO control
#					string, with the PUTMSG_FAO ergonomics (auto-cast, auto-count).
#					test_log_fao added (12 suites / 165 checks now).
#
#		29-AUG-2026	RRL	VERSION -> 1.5.1. The delivery unpacks into starlet-<ident>/ (was
#					utility_routines-master/), matching the <package>-<ident> archive rule -
#					each delivery lands in its own versioned directory.
#
#		31-AUG-2026	RRL	VERSION -> 1.5.2. The facility name is stamped into each message record
#					at inimsg() time (new trailing EMSG_RECORD.facname), removing the
#					second descriptor-list walk from every putmsg[d]_fao() call.
#
#		 1-SEP-2026	RRL	VERSION -> 1.5.3. House rule: no dollar-sign identifiers inside cmake
#					files - the history mentions of C names are rewritten without the sign
#					(the cmake-own brace expansions are unaffected).
#
#		 1-SEP-2026	RRL	VERSION -> 1.6.0. pattern_match() accepts the question mark as an alias
#					of the percent wildcard (exactly one octet).
#
#		 1-SEP-2026	RRL	VERSION -> 1.6.1. Documentation pulled up to date: README reflects the
#					delivery naming, LOG_FAO, the wildcard set, address directives, the
#					musl CI and the current test roster; the manuals gained Appendix B
#					(additions since the corpus) beside the refreshed Appendix A.
#
#		10-SEP-2026	RRL	VERSION -> 1.6.2. base64 / unbase64 added to utility_routines
#					(V.01-30): RFC 4648 with the bounded-buffer calling sequence,
#					strict decoder. The pair that BroProxy and BroAgent each kept in
#					a private header moves here. test_base64 added.
#
#		11-SEP-2026	RRL	VERSION -> 1.6.3. Fixed the MSG() macro in utility_routines.h
#					(V.01-30ECO1): it did not mask the facility off and so was not
#					the inverse of DEFMSG(). test_status_convention gained group 5,
#					which pins the condition-value layout field for field.
#
#		19-SEP-2026	RRL	VERSION -> 1.6.4. EMSG_RECORD gained a trailing mnemonic field
#					(V.01-31): a $XXX_MSGENT table stringises its own code into it,
#					and __util$inimsg() trims that down to the real VMS mnemonic
#					(e.g. "CONFOK") after the facility's own "$_". putmsg_fao /
#					putmsgd_fao glue it onto the envelope as %FAC-S-MNEMONIC, when
#					a record carries one; one that never set the field keeps the
#					plain %FAC-S- envelope this had before - test_putmsg_fao is
#					unchanged and still pins that fallback.
#
#		 3-OCT-2026	RRL	VERSION -> 1.6.5. The CRC-32 of utility_routines (V.01-32) picks
#					its engine at run time: PCLMULQDQ on x86-64, the CRC32
#					instructions on ARMv8 (HWCAP_CRC32), the tables elsewhere - the
#					same values, several times faster. test_crc32 added, run twice:
#					as it stands and under STARLET_CRC32=SOFTWARE.
#
#		 3-OCT-2026	RRL	VERSION -> 1.6.6. No build type named - Release: the set used to
#					be built with no optimization at all unless one was asked for,
#					which every host did not, and the table and ARMv8 CRC-32 engines
#					ran several times slower than they can (0.27 GB/s on the
#					Armbian hosts). NDEBUG comes with it, so the library's own
#					TRACE output is compiled out; a Debug build still has it.
#
#		 4-OCT-2026	RRL	VERSION -> 1.6.7. utility_routines V.01-33: __util$rotatelogfile()
#					rotates the log file of __util$deflog() past a size limit to
#					<file>.1 ... <file>.<keep> by rename, with no copying; deflog
#					called again closes its previous file. test_logrotate added.
#
#		 6-OCT-2026	RRL	VERSION -> 1.6.8. utility_routines V.01-33ECO1: the thread id
#					in the log-record prefix comes from syscall(SYS_gettid) - the
#					library now builds with the Android NDK (bionic).
#
#		20-OCT-2026	RRL	VERSION -> 1.6.9. utility_routines V.01-33ECO2: builds with
#					GCC 14 on Windows (MSYS2) - the address of the WSAMSG of
#					__util$syslog() cast to LPSOCKADDR.
#
#		22-OCT-2026	RRL	VERSION -> 1.6.10. Builds for Windows x64 with MinGW-w64 from
#					Linux (yaVNA's cmake/mingw-w64-x86_64.cmake): utility_routines
#					V.01-33ECO3, avproto X.94-11ECO2, cli_routines X.00-16ECO2 (no
#					<endian.h>/<arpa/inet.h>/O_CLOEXEC/NAME_MAX there, <windows.h>
#					in lower case); ws2_32 linked on WIN32. The tests run under
#					Wine, 15 of 17 - log_prefix and logrotate stay Linux-only.
#		22-OCT-2026	RRL	Still 1.6.10 (not released yet): utility_routines V.01-33ECO4 -
#					the log file on Windows shares delete, so rotation works there;
#					tests/test_logrotate passes on Windows 11 and is built for
#					Windows, but not run under Wine (its delete-pending differs).
#
#		31-OCT-2026	CLD	VERSION -> 1.6.11. utility_routines V.01-33ECO5: the ABBREV mode
#					of __util$lookup_key() fixed (it returned the entry past the
#					table); test_lookup_key added.
#
#		31-OCT-2026	CLD	VERSION -> 1.7.0. The defects found writing the new manuals are
#					fixed: utility_routines V.01-34 (queues, bzero, strelem, fill,
#					off-by-one writes, getparams/readconfig strict and abbreviating,
#					log severity/syslog/ms fraction, syslog no-host, thread-safe
#					inimsg; the movc5 and pattern-match headers rewritten), starlet
#					X.01-16 (FAO bounds, FAO$K_* condition values, time rules),
#					avproto X.94-12 (bounds-safe TLV), cli_routines X.00-17 (DCL
#					verb matching, strict values, __cli$get_keyword). Tests
#					fao_edge, tlv_hostile, cli_rules, queue, strings, params,
#					log_misc added; the manuals in doc/.
#
#		31-OCT-2026	CLD	VERSION -> 1.7.1. The eight items left from 1.7.0: avproto
#					X.94-12ECO1 (__tlv$lookup checks the wire length of fixed-size
#					records), utility_routines V.01-34ECO1 (an undefined log severity
#					returns STS$K_ERROR, a bad FAO status adds " [FAO <mnemonic>]" to
#					the record, OPTS$K_INT 1/2/8 unsigned and 4/0 signed int32, matching
#					quotes dropped from a value, __util$hex2bin validates, __util$deflog
#					comment), cli_routines X.00-17ECO1 (__cli$get_keyword WARN on an
#					empty value). Tests extended; the manuals brought to 1.7.1.
#		01-NOV-2026	CLD	VERSION -> 1.7.2. utility_routines V.01-34ECO2: UTIL$TLS by the
#					compiler, not by the platform - under MinGW GCC __declspec(thread)
#					was ignored and the log prefix cache (time, tid) was shared by all
#					the threads. test_log_tls added (Linux and Windows/Wine).
#		22-NOV-2026	RRL	VERSION -> 1.8.0. $FAO() - __util$fao with the parameters written plain,
#					cast and counted by FAO$_NARG/FAO$_EACH as $PUTMSG_FAO does, through the
#					new counted __util$faoc() (too few parameters: 0 and FAO$K_NOPRM);
#					tests/test_fao_macro.c.
#		12-NOV-2026	CLD	VERSION -> 1.7.3. A Debian package, libstarlet-dev (cpack -G DEB): the static library,
#					the headers, the CMake package and the manuals; the contact of
#					the maintainer was what CPack missed.  The code is not changed.
#		26-NOV-2026	RRL	VERSION -> 1.8.1. Builds on Darwin (macOS; iOS next): utility_routines V.01-34ECO03,
#					__gettid() through pthread_threadid_np(), CLOCK_REALTIME where there is no
#					CLOCK_REALTIME_COARSE, avproto.h byte order through <libkern/OSByteOrder.h>.
#		28-NOV-2026	RRL	VERSION -> 1.9.0. SCAN_FAO - the parsing counterpart of FAO, a new module
#					scanfao.c (X.01-00; starlet.h X.01-06): scan_faol/scan_faoc, the compiled
#					form (scan_fao_compile, scan_fao_runl/runc), strict fields with range
#					limits, the column of the error, literals case-insensitive (ASCII), the
#					typed destination wrappers; the codes NOMATCH ... TOOLONG.  Tests
#					scan_fao and scan_fao_types (a wrong destination type must not compile).
#		28-NOV-2026	RRL	VERSION -> 1.9.1. SCAN_FAO from the feedback of its first user (skshow),
#					scanfao.c X.01-01, starlet.h X.01-07: the skip prefix of a field (a field
#					checked in full, no destination parameter), the word end directive (blanks,
#					or a line end or the end of the input ahead), the compiled program in the
#					caller's storage. API CHANGE: the type SCAN_PROG is replaced by
#					SCAN_PROGHDR, a header (nops, cap, ops) over an array of SCAN_OP the
#					caller declares with the SCAN_PROG / SCAN_PROG_STATIC macros; a 1.9.0
#					declaration no longer compiles (on purpose), nor does a capacity
#					outside 1..65535 (see the reference manual 3.3.11); scan_fao_nops()
#					counts the elements; the code PRGOVF (0x5a) where the program is
#					full; SCAN_OP 40 -> 24 bytes.
#					Also in 1.9.1: FAO_C casts a pointer through uintptr_t (no pointer/int
#					cast warnings on 32-bit targets; a 32-bit pointer is now zero-extended)
#					and !AS/!AZ/!AC/!AD cast it back the same way; !SQ of INT64_MIN without
#					signed overflow (TheWorks 48-92); __util$getmsg() searches with a key of
#					the record type (clang UBSan: the compare read a 4-octet key as a record);
#					test_params endian-neutral, test_tlv clean on MIPS; a second workflow,
#					compilers.yml: gcc 12/13/14, clang, -m32, armhf, MIPS (both byte
#					orders), mips64el, riscv64, ppc64el under qemu, macOS, MinGW, MSVC.
#		29-NOV-2026	RRL	VERSION -> 1.9.2 (TheWorks 48-121). $ISINRANGE/$ISINRANGE2 compare 64-bit
#					images of the operands, each with its own sign, through the new inline
#					__util$isinrange64() (utility_routines V.01-34ECO05): a value outside the
#					int range is no longer truncated, so a result may change for such values;
#					__util$isinrange()/__util$isinrange2() keep their int signatures.
#					cli_routines X.00-17ECO02: a refused CLI$K_NUM value says what is expected
#					(decimal, 0x hexadecimal, octal with a leading 0), any white space before
#					the number is refused (LF/CR/VT/FF were taken).  __util$trim casts to
#					unsigned char for isspace() and no longer reads a byte past an all-blank
#					buffer.
#		29-NOV-2026	RRL	1.9.2 (cont.): $MIN/$MAX/$RANGE over 64-bit operands, each with its
#					own sign, in the type of "a < b ? a : b" (utility_routines
#					V.01-34ECO06); ctest minmax_types (tests/test_minmax_types.c,
#					cmake/check_minmax_types.cmake): a non-integer operand must not compile.
#		29-NOV-2026	RRL	1.9.2 (cont.): cli_routines X.00-17ECO03 - the CLI parse fails when there
#					is no memory for the item of the verb (it logged "Insufficient memory"
#					and succeeded; TheWorks todo of 29-NOV-2026).  ctest cli_*_nomem (Linux):
#					the five CLI tests built again with tests/cli_nomem.c and tests/nomem.c,
#					each of their parses repeated with each of its allocations failing.
#		29-NOV-2026	RRL	1.9.2 (cont.): utility_routines V.01-34ECO07 - __util$readconfig() fails
#					on a read error of the file (it was taken for the end of the file) and
#					refuses a line with a NUL octet (TheWorks todo of 29-NOV-2026).  ctest
#					readconfig (tests/test_readconfig.c); on Linux with -Wl,--wrap=fopen for
#					an I/O fault after each N octets of the file.
#		30-NOV-2026	RRL	1.9.2 (cont.): utility_routines V.01-34ECO08 - the memory ordering of the
#					spin lock and the queues (TheWorks todo of 30-NOV-2026): the wait reads the
#					lock word with an atomic load, ENTRY.queue and __QUEUE.count are relaxed
#					atomics, $QUECOUNT.  ctest queue_mt (tests/test_queue_mt.c, POSIX threads)
#					and, where -fsanitize=thread builds and runs, queue_mt_tsan.
#		 1-DEC-2026	RRL	VERSION -> 1.9.3. utility_routines V.01-34ECO09 - __util$lockspin() gives
#					up with STS$K_ERROR when its tries run out (a lock that stayed held was
#					waited for forever); __util$insqtail()/__util$insqhead() claim ENTRY.queue
#					under the lock with a compare and exchange (two insertions of one free
#					entry at once could both link it); the removals store ENTRY.queue = NULL
#					with release, the claim is an acquire (an entry moved between two queues at
#					once is ordered on weakly ordered CPUs).  ctest queue_mt, parts 3 to 5.
#		 1-DEC-2026	RRL	VERSION -> 1.9.4: the build where CI had not passed (utility_routines
#					V.01-34ECO10).  MinGW-w64: the log time by GetSystemTimeAsFileTime()
#					(clock_gettime() is in winpthreads), QUEUE_INITIALIZER with SRWLOCK_INIT,
#					the NOMSG text's number cast for its format; the tests link winpthreads
#					static for their timing; test_cli_rules skips /dev/null there.
#					__util$fill in int bounds (GCC 14 mips64el -Wstringop-overflow).  The
#					minmax_types check probes -ftrack-macro-expansion=0 (Clang refuses it).
#		 1-DEC-2026	RRL	VERSION -> 1.9.5. utility_routines V.01-34ECO11 - __util$strstr() checks
#					its arguments before any pointer arithmetic on them, __util$out() does not
#					clear its stack buffer; CMAKE_VERBOSE_MAKEFILE only in a top-level build;
#					README: GNU C11.  tests/test_strings.c: strstr and bin2hex.
#		 3-DEC-2026	RRL	VERSION -> 1.9.6. utility_routines V.01-34ECO12 - the Windows code is
#					chosen by _WIN32, never WIN32: __util$lockspin() tested WIN32 and
#					__util$unlockspin() _WIN32, so a build without WIN32 defined (clang-cl
#					without /DWIN32; MSVC did not compile that branch) locked with the GNU
#					exchange and unlocked with ReleaseSRWLockExclusive() (TheWorks 49-61).  The compile checks
#					scan_fao_types and minmax_types are given the build's C flags (and C++
#					flags for minmax_types): in the -m32 job they compiled in 64-bit mode
#					(TheWorks 48-96).
#		 3-DEC-2026	RRL	VERSION -> 1.9.7. The child of a fork() logs its own thread id (utility_routines.c
#					V.01-34ECO13, pthread_atfork(); TheWorks 49-67).  The Compilers workflow (TheWorks 49-69):
#					s_hexdig, s_dig2, s_fao$hexlc (starlet.c X.01-17ECO02) and spaces[] have room for the NUL of
#					their literals (GCC 15 -Wunterminated-string-initialization, MSYS2); test_readconfig wraps
#					fopen64() too (32-bit targets with _FILE_OFFSET_BITS=64: the armhf, mips and mipsel jobs of
#					the CI, Ubuntu 24.04 compilers);
#					queue_mt_tsan is not built in a cross build (ThreadSanitizer cannot set up its address space
#					under qemu-user: ppc64el); the macOS job runs on macos-15 (macos-14 is retired).
#		 3-DEC-2026	RRL	VERSION -> 1.9.8, the tests only (the library is the same as 1.9.7): the macOS
#					job - test_queue_mt gets the Darwin stand-in of pthread_barrier_*() from
#					tests/test_barrier.h (taken out of test_log_misc.c); test_readconfig fills the
#					addresses of its packed OPTS table at run time and test_strings' SYM_REC table
#					is automatic (the Darwin arm64 linker refuses a static pointer that is not
#					8-aligned); the MSYS2 jobs - test_logrotate's Windows helper is s_mkdtemp()
#					(newer mingw-w64 declares its own mkdtemp(): MSYS2 CI of 3-DEC-2026).
#		 3-DEC-2026	RRL	VERSION -> 1.9.9, the tests only (the library is the same as 1.9.7; TheWorks 49-77):
#					the MSYS2 jobs - a native Windows program has no /tmp and no /dev/null, so mkstemp()
#					failed and setlogfd, tlv_hostile and cli_rules captured nothing: their files go under
#					the current directory (TEST$TMP, TEST$NULL of tests/test_harness.h, also for
#					test_logrotate and test_log_overflow); the macOS job - the inet_pton() of Darwin takes a
#					group of 5+ hex digits and an octet with a leading zero ("::ffff:0192.168.1.10"), which
#					RFC 4291/3986 and glibc refuse: test_scan_fao requires the scanner to refuse such strings.
#		 4-DEC-2026	RRL	VERSION -> 1.9.10 (TheWorks 49-81). cli_routines.c X.00-17ECO04: the values of
#					CLI$K_IPV4 and CLI$K_IPV6 are checked by the scanner of $SCAN_FAO (!%I, !%6) instead of
#					inet_pton(), so the rules are the same on every platform (the inet_pton() of macOS takes a
#					group of 5+ hex digits and an octet with a leading zero); a refused address says what is
#					expected.  test_cli_rules: the refused lax forms and the valid ones ("::", "::ffff:1.2.3.4",
#					upper case hex).
#		 4-DEC-2026	RRL	VERSION -> 1.9.11 (TheWorks 49-89). cli_routines.c X.00-17ECO05, avproto.c X.94-12ECO02,
#					utility_routines.c V.01-34ECO14: the messages that went through the bare $LOG (printf
#					directives) go through $LOG_FAO; the hex values of avproto are upper case, the former %#x ones zero-filled.
#					The programmer's guides en/ru: the header brought to 1.9.11.
#		 7-DEC-2026	RRL	VERSION -> 1.10.0 (TheWorks 50-3, stages 0 and 1). utility_routines.c V.01-35: the failed
#					writes of the log are counted and summarised (%UTILS-W-LOGWRERR), a cut record is always
#					marked; the log ring, opt-in (__util$logring_init/end, __util$logdrain, __util$logflush,
#					__util$logfd, __util$logstat).  tests/test_logring.c (POSIX), and test_logring_tsan with the
#					library sources built under ThreadSanitizer.  The manuals en/ru: the log ring.
#		 7-DEC-2026	RRL	1.10.0 (cont.): the review of the log ring - utility_routines.c V.01-35 (cont.),
#					tests/test_logring.c: dup2() over the descriptor, a non-blocking pipe, a torn line,
#					the summary order, fork(), ERROR waits of several threads, the longest loss record.
#		 7-DEC-2026	RRL	1.10.0 (cont.): synchronous ERROR/FATAL, the crash dump (LOGCRASH), STARLET_LOGRING=OFF,
#					datagram sockets; tests/test_logring.c: the crash cases (SIGSEGV, abort(), abort() while
#					threads log, a stack overflow), a datagram socket, a record in part then dup2().
#		 8-DEC-2026	RRL	1.10.0 (cont.): the crash handling made simple (the owner's decision): the dump only on
#					a fatal path, __util$logcrash() for the program's own handlers, the ring closed after a dump;
#					tests: the default action of each fatal signal against the same run without the ring, a handler
#					of the program (no dump), __util$logcrash() then _exit(), logring_end() during a dump.
#		 8-DEC-2026	RRL	1.10.0 (cont.): the sixth review - tests/test_logring_dgfail.c (send() wrapped: one datagram
#					refused, only that record lost), a short PAD in the dump, exit handlers, FATAL with one limit.
#		 8-DEC-2026	RRL	1.10.0 (cont.): the seventh review - the exit flush which runs out of time is counted;
#					tests/test_logring.c.
#		 9-DEC-2026	RRL	1.10.0 (cont.): the eighth review - exit() from a signal handler inside a log call is not
#					supported (the test of it removed); flush with failed writes (LOGWRERR); the read end of a
#					pipe as the log descriptor; tests/test_logring_dgfail.c added to git.
#		 9-DEC-2026	RRL	1.10.0 (cont.): the ninth review - the names in LOGLOST only cut (no CRC, no '~').
#		 9-DEC-2026	RRL	1.10.1: tests/test_logring.c on aarch64 - no trap on a division by zero, __builtin_trap()
#				is SIGTRAP; the siglongjmp case skipped under TSan there (it keeps the signal context).
#				utility_routines.c V.01-35ECO01: SIGTRAP handled by the crash dump as well; the slow-consumer test
#				sums every LOGLOST line (more than one loss episode under TSan on a slow machine).
#		17-DEC-2026	RRL	VERSION -> 1.10.2 (TheWorks 50-23). cli_routines.c X.00-17ECO06: a negated qualifier
#					(/NO<name>, --no<name>) in the place of an optional parameter is a qualifier - it was
#					"Unrecognized qualifier" ("SET LLDP /NOSYSTEM_NAME"), or the value of a FILE/DEVICE parameter.
#					tests/test_cli_negated.c (and its allocation sweep test_cli_negated_nomem).  The manuals en/ru.
#		19-DEC-2026	RRL	VERSION -> 1.10.3 (TheWorks 51-1, 51-2). cli_routines.c X.00-17ECO07: a repeated qualifier -
#					"last wins" for the value as for the state (__cli$get_value gave the first); a list adds its
#					elements on a repeat, /NO<name> drops them; "/NO<name>=value" refused (was dropped silently);
#					"/NODETAIL eth0" - a surplus word, not "Value must follow '='".  tests/test_cli_negated.c.
#		20-DEC-2026	RRL	VERSION -> 1.10.4. cli_routines.c X.00-17ECO08: a CLI$K_OPT qualifier is a switch - "/DETAIL=x"
#					(and "/DETAIL=") refused, the value was stored.  Parameters and qualifiers in any order, as in
#					the DCL: a word after a qualifier takes the next free parameter (it failed the parse).
#					tests/test_cli_negated.c, tests/test_cli_filepath.c.
#		20-DEC-2026	RRL	VERSION -> 1.10.5. cli_routines.c X.00-17ECO09: "last wins" for a list too, as in the DCL
#					("/TAG=(a,b) /TAG=c" is c, it was a, b, c; "/TAG=a /TAG" - no element, it kept a).
#					tests/test_cli_negated.c.  The manuals en/ru.
#		21-DEC-2026	RRL	VERSION -> 1.11.0 (TheWorks 49-68, 49-76). utility_routines.h: FAO$_NARG/FAO$_EACH count by
#					__VA_OPT__ where it works (a strict -std=c11 build counted "$LOG_FAO(sev, text)" as one
#					empty parameter); ILE2, ILE3, EMSG_RECORD, EMSG_RECORD_DESC, KWDENT, OPTS, SYM_REC naturally
#					aligned (pack 8): a static table of them did not link on macOS arm64 - their layout changes.
#					tests/test_layout.c (strict C11).  The manuals en/ru.
#		25-DEC-2026	RRL	VERSION -> 1.11.1. The library links Threads::Threads PUBLIC (POSIX) and StarLetConfig.cmake
#					finds Threads: on glibc older than 2.34 (Ubuntu 20.04, gw1/gw3) libpthread is separate, and
#					the six test_cli_*_nomem tests and test_layout (and a client that linked only StarLet::starlet)
#					did not link: the log ring's mutexes, pthread_atfork() of the cached thread id, the
#					pthread_key_*() of the crash handler's signal stack.  No source change.  Manuals en/ru:
#					the target brings Threads, the build without CMake lists scanfao.c and links -pthread.
#		29-DEC-2026	CLD	VERSION -> 1.12.0. The stack of the loggers (utility_routines.c V.01-36): the _FAO
#					routines format straight into the record buffer (2 KB less per call), UTIL$SZ_OUTBUF may be
#					given by the client build (-D, #ifndef), the loss record of the ring is built in static buffers.
#					The 64-bit atomics of the log ring on a 32-bit target without them (mips, mipsel): the target
#					links libatomic - statically, the plain -latomic otherwise (STARLET_ATOMIC64_*); the tests of
#					the cross builds of mips/mipsel did not link since 1.10.
#---


cmake_minimum_required(VERSION 3.10)

cmake_policy(SET CMP0048 NEW)
project(StarLet  VERSION 1.12.0 DESCRIPTION "Utility Routines" LANGUAGES C)

# Included AFTER project() so a language (and thus the target architecture) is
# known - GNUInstallDirs needs it to pick the default lib dir.
include(CMakePrintHelpers)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# The verbose make output is for a build of StarLet itself, not for a project that takes it in by
# add_subdirectory() (CMake 3.10 has no PROJECT_IS_TOP_LEVEL).
if ( CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR )
	set(CMAKE_VERBOSE_MAKEFILE ON)
endif()
set(CMAKE_COLOR_MAKEFILE   ON)
set(CMAKE_C_STANDARD 11)
#set (CMAKE_C_COMPILER /usr/bin/clang)                                                  # Only for debug\test purpose


# Predefine project
set( CPACK_PACKAGE_NAME  "${PROJECT_NAME}")
set( CPACK_PACKAGE_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set( CPACK_PACKAGE_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set( CPACK_PACKAGE_VERSION_PATCH ${PROJECT_VERSION_PATCH})


add_definitions( -D__ARCH__NAME__="${CMAKE_HOST_SYSTEM_PROCESSOR}" )


if (__MAIN_FOR_DEBUG__)
	add_definitions( -D__MAIN_FOR_DEBUG__=1)
endif()

#	No build type named - Release, as HELP does it: without one the compiler is
#	given no optimization and no NDEBUG.  cmake -DCMAKE_BUILD_TYPE=Debug for the
#	tracing build.
if ( NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES )
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
	message(STATUS "No build type named, assuming ${CMAKE_BUILD_TYPE}")
endif()

if (CMAKE_BUILD_TYPE)
	string(TOLOWER ${CMAKE_BUILD_TYPE} build_type)                                  # Additional definitions for DEBUG builds
endif()

if (build_type STREQUAL debug)
	add_definitions( -D_DEBUG=1 -D__TRACE__=1 -DDEBUG=1)                            # Add "-w" to disable warnings
endif()




include_directories (
		./
)

set (SRC_LIST
	avproto.c
	avproto.h
	cli_routines.c
	cli_routines.h
	utility_routines.c
	utility_routines.h
	starlet.c
	starlet.h
	scanfao.c
)

add_library (starlet STATIC
		${SRC_LIST}
)

# Export the header directory so consumers that add_subdirectory()/FetchContent() this
# project get the include path automatically when they link against 'starlet'.
target_include_directories (starlet PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
		$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
	)

	# In-tree consumers (add_subdirectory / FetchContent) get the SAME namespaced
	# target as find_package() consumers.
	add_library (StarLet::starlet ALIAS starlet)

# 1.11.1: the library uses pthread (the log ring's mutexes, pthread_atfork, the crash handler's keys): a client gets the thread library through the
# target, also where it is not in libc (glibc < 2.34); StarLetConfig.cmake finds Threads for find_package() clients
if (NOT WIN32)
	find_package (Threads REQUIRED)
	target_link_libraries (starlet PUBLIC Threads::Threads)
endif()

# 1.12.0: the log ring has 64-bit atomics (__atomic_*_n on uint64_t). A 32-bit target without them in hardware (mips,
# mipsel, ...) takes them from libatomic: the target brings it - statically, so that neither the library nor a program
# gets a run-time dependency on libatomic.so.1 for a few counters (the plain -latomic if a static one cannot be linked)
if (NOT MSVC)
	include (CheckCSourceCompiles)
	set (l_atomic_src "#include <stdint.h>
static uint64_t s_v;
int main (void) { __atomic_store_n(&s_v, 1, __ATOMIC_RELAXED); return (int) __atomic_add_fetch(&s_v, 1, __ATOMIC_SEQ_CST) + (int) __atomic_load_n(&s_v, __ATOMIC_ACQUIRE); }")

	check_c_source_compiles ("${l_atomic_src}" STARLET_ATOMIC64_BUILTIN)

	if (NOT STARLET_ATOMIC64_BUILTIN)
		set (l_atomic_static "-Wl,--push-state,-Bstatic,-latomic,--pop-state")
		set (CMAKE_REQUIRED_LIBRARIES "${l_atomic_static}")
		check_c_source_compiles ("${l_atomic_src}" STARLET_ATOMIC64_LIBATOMIC_STATIC)
		set (CMAKE_REQUIRED_LIBRARIES "atomic")
		check_c_source_compiles ("${l_atomic_src}" STARLET_ATOMIC64_LIBATOMIC)
		unset (CMAKE_REQUIRED_LIBRARIES)

		if (STARLET_ATOMIC64_LIBATOMIC_STATIC)
			target_link_libraries (starlet PUBLIC "${l_atomic_static}")
			message (STATUS "StarLet: 64-bit atomics from libatomic (static)")
		elseif (STARLET_ATOMIC64_LIBATOMIC)
			target_link_libraries (starlet PUBLIC atomic)
			message (STATUS "StarLet: 64-bit atomics from libatomic (shared)")
		else ()
			message (FATAL_ERROR "StarLet: no 64-bit atomics on this target, not even by libatomic")
		endif ()
	endif ()
endif ()

if (WIN32)
	# Winsock (__util$syslog(), the CLI's address values); WSASendMsg() needs Vista or later
	target_link_libraries (starlet PUBLIC ws2_32)
	target_compile_definitions (starlet PRIVATE _WIN32_WINNT=0x0600)
endif()


if (__MAIN_FOR_DEBUG__)
	add_executable ( starlet.exe ${SRC_LIST})
endif()


# ---------------------------------------------------------------------------
# Regression tests.  Enabled by default; run with 'ctest' after building.
# Locks in the OpenVMS condition-value convention (1 & status) across the
# time facility - see tests/test_status_convention.c.
# ---------------------------------------------------------------------------
option (BUILD_TESTING "Build the regression tests" ON)

if (BUILD_TESTING)
	enable_testing()

	set (STARLET_TESTS status_convention cli_features tlv cli_help log_overflow setlogfd putmsg_fao cli_nested cli_filepath fao_addr pattern_match log_fao base64 crc32 lookup_key
		fao_edge fao_macro tlv_hostile cli_rules queue strings params log_misc log_tls scan_fao readconfig cli_negated)
	# logrotate: Windows passes it (Windows 11, 22-OCT-2026); Wine does not - its delete-pending name of a removed,
	# still-open file differs from Windows, so a cross build that runs its tests under Wine leaves it out
	if (NOT (WIN32 AND CMAKE_CROSSCOMPILING_EMULATOR MATCHES "wine"))
		list (APPEND STARLET_TESTS logrotate)
	endif()
	# Linux-only for now: log_prefix reads the thread id through syscall(SYS_gettid)
	if (NOT WIN32)
		list (APPEND STARLET_TESTS log_prefix)
	endif()
	# 1.9.2: the spin lock and the queues under several threads (POSIX threads, GNU atomics)
	if (NOT WIN32 AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
		list (APPEND STARLET_TESTS queue_mt)
	endif()
	# 1.10.0: the log ring (TheWorks 50-3) - POSIX only (no ring on Windows)
	if (NOT WIN32 AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
		list (APPEND STARLET_TESTS logring)
	endif()

	if (NOT WIN32)
		find_package (Threads REQUIRED)
	endif()

	foreach (t ${STARLET_TESTS})
		add_executable (test_${t} tests/test_${t}.c)
		target_link_libraries (test_${t} starlet)
		if (NOT WIN32)
			target_link_libraries (test_${t} Threads::Threads)	# test_log_misc runs threads
		elseif (MINGW)
			# the timing of a few tests is clock_gettime(), in winpthreads there: linked static, no DLL to find
			target_link_libraries (test_${t} -Wl,-Bstatic pthread -Wl,-Bdynamic)
		endif()
		add_test (NAME ${t} COMMAND test_${t})
	endforeach()

	# 1.9.2: an I/O fault of the configuration file after each N octets - the fopen() of the library comes to the
	# test (GNU ld/lld --wrap), which hands it a stream that fails with EIO.  Linux (glibc, musl: fopencookie)
	if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
		target_compile_definitions (test_readconfig PRIVATE __TEST_FOPEN_WRAP__)
		target_link_libraries (test_readconfig "-Wl,--wrap=fopen,--wrap=fopen64")	# fopen64: 32-bit with _FILE_OFFSET_BITS=64 (1.9.7)
	endif()

	# 1.10.0: the log ring and a datagram refused (send() wrapped by GNU ld --wrap) - Linux
	if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
		add_executable (test_logring_dgfail tests/test_logring_dgfail.c)
		target_link_libraries (test_logring_dgfail starlet Threads::Threads "-Wl,--wrap=send")
		add_test (NAME logring_dgfail COMMAND test_logring_dgfail)
	endif()

	# 1.9.2: queue_mt once more under ThreadSanitizer, which must report nothing (any report fails the test).  Only where a
	# program built with -fsanitize=thread runs here, not in a cross build (TSan under qemu-user
	# fails to set up its memory: ppc64el, 1.9.7), and not in a build that is sanitized already (one runtime only)
	string (TOUPPER "${CMAKE_BUILD_TYPE}" l_btype)
	if (NOT WIN32 AND NOT CMAKE_CROSSCOMPILING AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang"
		AND NOT " ${CMAKE_C_FLAGS} ${CMAKE_C_FLAGS_${l_btype}} ${CMAKE_EXE_LINKER_FLAGS} " MATCHES "-fsanitize")
		include (CheckCSourceRuns)
		set (CMAKE_REQUIRED_FLAGS "-fsanitize=thread")
		set (CMAKE_REQUIRED_LIBRARIES "-fsanitize=thread")
		check_c_source_runs ("int main (void) { return 0; }" STARLET_HAVE_TSAN)
		unset (CMAKE_REQUIRED_FLAGS)
		unset (CMAKE_REQUIRED_LIBRARIES)

		if (STARLET_HAVE_TSAN)
			add_executable (test_queue_mt_tsan tests/test_queue_mt.c)
			target_compile_options (test_queue_mt_tsan PRIVATE -fsanitize=thread -g)
			target_link_libraries (test_queue_mt_tsan starlet Threads::Threads -fsanitize=thread)
			add_test (NAME queue_mt_tsan COMMAND test_queue_mt_tsan)
			set_tests_properties (queue_mt_tsan PROPERTIES ENVIRONMENT "TSAN_OPTIONS=halt_on_error=1:exitcode=66")

			# 1.10.0: the log ring under ThreadSanitizer - the library sources are built into the test with -fsanitize=thread,
			# so the ring's own locking is checked too (the starlet library of this build is not instrumented)
			add_executable (test_logring_tsan tests/test_logring.c ${SRC_LIST})
			target_compile_options (test_logring_tsan PRIVATE -fsanitize=thread -g)
			target_link_libraries (test_logring_tsan Threads::Threads -fsanitize=thread)
			add_test (NAME logring_tsan COMMAND test_logring_tsan)
			set_tests_properties (logring_tsan PROPERTIES ENVIRONMENT "TSAN_OPTIONS=halt_on_error=1:exitcode=66;STARLET_LOGRING_QUICK=1")
		endif()
	endif()

	# The tables too, not only the engine this processor gets
	add_test (NAME crc32_software COMMAND test_crc32)
	set_tests_properties (crc32_software PROPERTIES ENVIRONMENT "STARLET_CRC32=SOFTWARE")

	# 1.11.0 (TheWorks 49-68, 49-76): the FAO argument count and the layout of the structures with pointers, built in
	# strict ISO C11 - the GNU comma elision does not apply there, and a static table with a pointer at an odd offset
	# does not link on macOS arm64.  Not MSVC: its preprocessor is checked by its own job.
	if (NOT MSVC)
		add_executable (test_layout tests/test_layout.c)
		set_target_properties (test_layout PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
		target_link_libraries (test_layout starlet)
		add_test (NAME layout COMMAND test_layout)
	endif()

	# 1.9.2: the allocation sweep of the CLI parser - each CLI test built once more, its parses recorded and, at the
	# exit, repeated with every allocation of each made to fail in turn (tests/nomem.c, tests/cli_nomem.c): a parse
	# must fail or be whole, never succeed half-built.  Linux only (the allocator replaced in the image, dlsym
	# RTLD_NEXT); GCC and Clang (-include); not for a static image nor a sanitizer runtime linked into the image
	# (Clang's default, GCC -static-libasan): its allocator would lose to the stand-in.  The sweep objects are built
	# without the -include.
	if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang"
		AND NOT " ${CMAKE_C_FLAGS} ${CMAKE_EXE_LINKER_FLAGS} " MATCHES " -static(-pie)? |-static-lib(asan|ubsan|tsan|lsan) "
		AND NOT (CMAKE_C_COMPILER_ID MATCHES "Clang" AND "${CMAKE_C_FLAGS}" MATCHES "-fsanitize" AND NOT "${CMAKE_C_FLAGS}" MATCHES "-shared-libsan"))
		add_library (clinomem OBJECT tests/cli_nomem.c tests/nomem.c)
		# The allocator stand-in is called while a sanitizer runtime sets itself up, before its shadow memory
		# exists: it must not be instrumented
		set_source_files_properties (tests/nomem.c PROPERTIES COMPILE_FLAGS -fno-sanitize=all)
		foreach (t cli_features cli_help cli_nested cli_filepath cli_rules cli_negated)
			add_executable (test_${t}_nomem tests/test_${t}.c $<TARGET_OBJECTS:clinomem>)
			target_compile_options (test_${t}_nomem PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_nomem.h)
			target_link_libraries (test_${t}_nomem starlet ${CMAKE_DL_LIBS})
			add_test (NAME ${t}_nomem COMMAND test_${t}_nomem)
		endforeach()
	endif()

	# The typed destination wrappers of the scanner: the right types compile, a wrong one must not.
	# GCC and Clang only (the flag that makes the diagnostic an error everywhere is theirs).
	# The build's own C flags go to each compile (TheWorks 48-96): the x86-32 job's -m32 is in CMAKE_C_FLAGS, so
	# without them the check tested the 64-bit wrappers there.  Also the build type's flags (single-config generators: with a
	# multi-config one CMAKE_BUILD_TYPE is empty and only CMAKE_C_FLAGS go), the compiler's first
	# argument, the target and sysroot of a cross toolchain; the script splits the string as the build does.
	if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
		string (TOUPPER "${CMAKE_BUILD_TYPE}" l_btype)
		set (l_cflags "${CMAKE_C_COMPILER_ARG1} ${CMAKE_C_FLAGS}")
		if (l_btype)
			string (APPEND l_cflags " ${CMAKE_C_FLAGS_${l_btype}}")
		endif()
		if (CMAKE_C_COMPILER_TARGET AND CMAKE_C_COMPILER_ID MATCHES "Clang")
			string (APPEND l_cflags " --target=${CMAKE_C_COMPILER_TARGET}")
		endif()
		if (CMAKE_SYSROOT)
			string (APPEND l_cflags " --sysroot=${CMAKE_SYSROOT}")
		endif()
		string (STRIP "${l_cflags}" l_cflags)

		add_test (NAME scan_fao_types COMMAND ${CMAKE_COMMAND}
			-DCC=${CMAKE_C_COMPILER} "-DCFLAGS=${l_cflags}" -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/tests/test_scan_fao_types.c
			-DINC=${CMAKE_CURRENT_SOURCE_DIR}
			-P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_compile_fail.cmake)

		# 1.9.2: $MIN/$MAX/$RANGE take integers of up to 64 bits only; C++ too where a C++ compiler is found
		# The same C flags as above; C is the only language of the project, so for C++ only what CMAKE_CXX_FLAGS
		# (and CMAKE_CXX_FLAGS_<build type>) give on the command line: a 32-bit build must give -m32 in
		# CMAKE_CXX_FLAGS too (the x86-32 job does), or it checks C++ in the host's mode
		find_program (STARLET_CXX NAMES c++ g++ clang++)
		set (l_cxxflags "${CMAKE_CXX_FLAGS}")
		if (l_btype)
			string (APPEND l_cxxflags " ${CMAKE_CXX_FLAGS_${l_btype}}")
		endif()
		string (STRIP "${l_cxxflags}" l_cxxflags)
		add_test (NAME minmax_types COMMAND ${CMAKE_COMMAND}
			-DCC=${CMAKE_C_COMPILER} "-DCFLAGS=${l_cflags}" -DCXX=${STARLET_CXX} "-DCXXFLAGS=${l_cxxflags}" -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/tests/test_minmax_types.c
			-DINC=${CMAKE_CURRENT_SOURCE_DIR}
			-P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_minmax_types.cmake)
	endif()
endif()


# ---------------------------------------------------------------------------
# Installation and packaging.
#
#   cmake -B build
#   cmake --build build
#   cmake --install build --prefix /usr/local
#
# A consumer then uses, with no add_subdirectory()/FetchContent():
#   find_package(StarLet REQUIRED)
#   target_link_libraries(app PRIVATE StarLet::starlet)
# ---------------------------------------------------------------------------

#
#	A consumer that add_subdirectory()es this set wants the target, not the
#	packaging: its own install rules and its own CPack configuration must not
#	be joined by ours. PROJECT_IS_TOP_LEVEL would say it in one word, but it
#	arrived in CMake 3.21 and the minimum here is 3.10.
#
if ( CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR )

# The static library plus its usage requirements (the include dir) go into an export set.
install (TARGETS starlet
	EXPORT   StarLetTargets
	ARCHIVE  DESTINATION ${CMAKE_INSTALL_LIBDIR}
	LIBRARY  DESTINATION ${CMAKE_INSTALL_LIBDIR}
	RUNTIME  DESTINATION ${CMAKE_INSTALL_BINDIR}
	INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

# Public headers.
install (FILES
	utility_routines.h
	avproto.h
	cli_routines.h
	starlet.h
	DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

# The manuals (doc/), where they were rendered: <prefix>/share/doc/starlet
install (FILES
	doc/starlet_programmers_guide.pdf
	doc/starlet_programmers_guide_ru.pdf
	doc/starlet_reference_manual.pdf
	doc/starlet_reference_manual_ru.pdf
	DESTINATION ${CMAKE_INSTALL_DOCDIR}
	OPTIONAL
)

# The exported targets, under the StarLet:: namespace.
install (EXPORT StarLetTargets
	FILE        StarLetTargets.cmake
	NAMESPACE   StarLet::
	DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/StarLet
)

# The package config + version files, so find_package(StarLet) resolves.
configure_package_config_file (
	${CMAKE_CURRENT_SOURCE_DIR}/cmake/StarLetConfig.cmake.in
	${CMAKE_CURRENT_BINARY_DIR}/StarLetConfig.cmake
	INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/StarLet
)
write_basic_package_version_file (
	${CMAKE_CURRENT_BINARY_DIR}/StarLetConfigVersion.cmake
	VERSION       ${PROJECT_VERSION}
	COMPATIBILITY SameMajorVersion
)
install (FILES
	${CMAKE_CURRENT_BINARY_DIR}/StarLetConfig.cmake
	${CMAKE_CURRENT_BINARY_DIR}/StarLetConfigVersion.cmake
	DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/StarLet
)

# Optional: binary/source packages via 'cpack' in the build dir.
#
#	The Debian package (cpack -G DEB) is named as Debian names a library for the
#	developer, libstarlet-dev: the static libstarlet.a, its headers, the CMake package
#	(find_package(StarLet)) and the manuals.  Built with -DCMAKE_INSTALL_PREFIX=/usr,
#	the library goes where GNUInstallDirs puts it, lib/<triplet> on Debian.
#
set (CPACK_PACKAGE_CONTACT			"StarLet Squad and Ruslan R. Laishev <polylab240@gmail.com>")
set (CPACK_PACKAGE_VENDOR			"StarLet Squad")
set (CPACK_PACKAGE_DESCRIPTION_SUMMARY		"StarLet utility routines - OpenVMS-flavoured building blocks for C")
set (CPACK_DEBIAN_PACKAGE_NAME			"libstarlet-dev")
set (CPACK_DEBIAN_FILE_NAME			DEB-DEFAULT)
set (CPACK_DEBIAN_PACKAGE_SECTION		libdevel)
set (CPACK_DEBIAN_PACKAGE_PRIORITY		optional)
set (CPACK_DEBIAN_PACKAGE_HOMEPAGE		"https://github.com/SysMan-One/utility_routines")
set (CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION ON)

include (CPack)

endif()					# CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR

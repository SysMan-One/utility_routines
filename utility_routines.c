#define	__MODULE__	"UTIL$"
#define	__IDENT__	"V.01-36ECO01"
#define	__REV__		"1.36.1"


/*
**  Abstract: General purpose and utility routines - logging ($LOG, $LOG_FAO, $PUTMSG_FAO and the message catalogue), option/configuration
**	parsing, SYSLOG, log rotation, queue and string helpers, CRC-32, base64, pattern matching.  Routines of the module are listed in utility_routines.h.
**	Thread-safety: the log-record prefix caches the time and the thread id per thread; a fork() child fetches its own tid again (see s_util$gettid()).
**	The log ring (1.10.0) takes the records of all threads under its lock; see __util$logring_init().
**
**  Author: StarLet Squad and Ruslan R. Laishev (AKA: BadAss SysMan)
**
**  Creation date: 4-SEP-2017
**
**  Modification history:
**
**	25-SEP-2017	RRL	Added __util$log2buf(): format a message into the given buffer.
**	 5-OCT-2017	RRL	Added __util$syslog() (message to a SYSLOG server); __util$setlogfile -> util$deflog() accepts a SYSLOG IP address.
**	 6-OCT-2017	RRL	Adopted __util$syslog() for M$ Windows.
**	12-OCT-2017	RRL	Added conditional blocks on the __SYSLOG__; other changes to improve stability of code.
**	27-APR-2018	RRL	OPTS$K_INT accepts decimals and hexadecimals, atoi() replaced with strtoul().
**	28-MAY-2018	RRL	Correct text of message.
**	 6-AUG-2018	SYS	Added a support for 64-bits long in the routines related option's processing.
**	10-NOV-2018	RRL	Recoded logging related routines to use 'fd' instead of FILE.
**	12-NOV-2018	RRL	__util$rewindlog() truncates the file at begin after rewinding.
**	23-NOV-2018	RRL	Fixed lseek()->29 on STDOUT_FILENO in the __util$rewindlogfile().
**	23-APR-2019	RRL	Recoded __util$readconfig() to allow similar keywords like /NSERVER and /NSERVER6.
**	 4-JUN-2019	RRL	Improved output buffer security in the $trace(), $log(), $logd(), $log2buf() routines.
**	25-JUN-2019	ARL	Special changes for Android;
**			RRL	small changes in the __utility$trace().
**	 8-JUL-2019	RRL	Improved code quality in the routines processing of configuration options.
**	 5-OCT-2019	RRL	Adopted gettid() for APPLE/OSX.
**	30-DEC-2019	RRL	Improved error handling during processing _CONF option.
**	19-MAR-2020	RRL	Added O_APPEND flag in call of open() in the __util$deflog().
**	 7-MAY-2020	RRL	Fixed incorrect value of 'mode' argument of open() under Windows.
**	17-MAR-2021	RRL	V.01-01 : Added a set of routines to mimic to $GETMSG/$PUTMSG service routines.
**	18-MAR-2021	RRL	V.01-01ECO1 : Adopting for WIN32.
**	25-APR-2021	RRL	Added has been lost __util$out().
**	 7-APR-2021	RRL	V.01-01ECO2 : Fixed $PUTMSGD().
**	10-AUG-2021	RRL	V.01-01ECO3 : Added missing dup2 for STDERR/STDOUT_FILENO; improved BUFOVF checking.
**	12-AUG-2021	RRL	V.01-01ECO4 : Fixed incorrect length of the buffer in the __util$trace().
**	 8-SEP-2021	RRL	V.01-01ECO5 : Win32 related corrections; removed useless stuff (getcpu()).
**	28-SEP-2021	Anton	V.01-01ECO6 : Changes to allow to use an external message handler for accept messages;
**			RRL	cleanup from unused stuff, small other fixes.
**	27-OCT-2021	RRL	V.01-01ECO7 : Added some more GCC related stuff to compile w/o warnings.
**	14-JUN-2022	RRL	V.01-02 : Added some routines.
**	10-NOV-2021	RRL	V.01-02ECO1 : Reduced compilation warnings.
**	 9-DEC-2022	RRL	V.01-02ECO2 : Reduced GCC's compilation warnings.
**	14-FEB-2023	RRL	V.01-03 : __util$vfao - like SYS$FAO of OpenVMS!
**	14-FEB-2023	RRL	V.01-04 : Added SYS_FAOL from Dave Jonse OSU WEB with some cosmetic changes for more readability.
**	24-MAY-2024	RRL	V.01-04ECO1 : Fixed possible buffer overrun in the __util$dumphex().
**	24-APR-2026	RRL	V.01-05 : Added support for parsing CLI option started with "--" (--trace --logfile ...).
**	27-JUL-2026	RRL	V.01-06 : Memory-safety fixes: overruns in uint32_2_dec, faohex, vfao, s_fmt_pad, s_fmt_unsigned (64-bit !xQ/!xL), s_fmt_time (!%D/!%T),
**				the inverted "no config file" guard and the NSERVERXYZ prefix match in readconfig, -Wsign-compare, Doxygen blocks -> VMS style.
**	27-JUL-2026	RRL	V.01-07 : __util$crc32c() (the IEEE CRC-32, not Castagnoli): portable slice-by-8 core (~4.5x) and an ARMv8 crc32b/crc32x path.
**	28-JUL-2026	RRL	V.01-08 : Removed the legacy FAO facility (now __util$fao/__util$faol of the starlet module); static __msgcmp() -> s_msgcmp();
**				__util$faohex() retained; dropped the vestigial #if __util_DEBUG__ block.
**	30-JUL-2026	RRL	V.01-09 : __util$remqent() - fixed removal of the head, the tail or the only element (NULL left link).
**	30-JUL-2026	RRL	V.01-10 : Documentation pass - a VMS-style **++ / **-- header for every routine, in-code comments, __MAIN_FOR_DEBUG__ demo main
**				documented, LF line endings (see .gitattributes).  No functional change.
**	01-AUG-2026	RRL	V.01-11 : __util$log()/__util$log2buf() rejected STS$K_FATAL (clamped to STS$K_UNDEF); the accepted range widened to STS$K_FATAL.
**	01-AUG-2026	RRL	V.01-12 : The nine best-effort log writes go through s_util$logwrite() which consumes write()'s result (warn_unused_result).
**	01-AUG-2026	RRL	V.01-13 : Fixed two stack overflows: __util$out()/__util$putmsg() appended <LF> at the REQUIRED offset of (v)snprintf(), not the
**				WRITTEN one; clamps tightened to UTIL$SZ_OUTBUF - 1 (no uninitialized padding in the log).  tests/test_log_overflow.c.
**	01-AUG-2026	RRL	V.01-14 : __util$log2buf() no longer overflows the CALLER's buffer: clamp to outsz-1, clamped prefix length, outsz < 1 guard.
**	01-AUG-2026	RRL	V.01-15 : The p_cb_log_f diversion hook is honoured by $log/$logd/$putmsg/$putmsgd too (it was by out/trace/dumphex only).
**	01-AUG-2026	RRL	V.01-16 : Removed the p_cb_log_f hook and its global; all logging goes straight to g_logoutput, redirect with __util$deflog().
**	01-AUG-2026	RRL	V.01-17 : Added __util$setlogfd(): point the logging at an already-open descriptor (e.g. stderr) without dup2().
**	 3-AUG-2026	RRL	V.01-18 : Added __util$putmsg_fao()/__util$putmsgd_fao() ($PUTMSG_FAO): catalogue record formatted as an FAO control string.
**	 3-AUG-2026	RRL	V.01-19 : $PUTMSG_FAO() casts each parameter to fao_prm_t itself (FAO$_EACH), 0..16 parameters.
**	 3-AUG-2026	RRL	V.01-20 : Under NDEBUG the no-op $IFTRACE() references its condition via sizeof (no -Wunused-variable in a release build).
**	 3-AUG-2026	RRL	V.01-21 : $PUTMSG_FAO() derives the parameter count from the list itself (FAO$_NARG).
**	 7-AUG-2026	RRL	V.01-22 : s_msgcmp() compares the message number ($MSG), so one record serves any severity; the severity shown is the caller's ($SEV).
**	 7-AUG-2026	RRL	V.01-23 : s_msgcmp() compares facility then message number; putmsg_fao/putmsgd_fao prefix a found record with %<S>- of the caller.
**	 7-AUG-2026	RRL	V.01-24 : Restored the facname field in EMSG_RECORD_DESC; a record is framed with the OpenVMS envelope %<facility>-<S>-<text>.
**	13-AUG-2026	RRL	V.01-25 : The log-record prefix is rendered by s_util$prefix() (per-thread time cache, hand-made digits, tid fetched once per
**				thread; $LOG 1216 -> 302 ns); dumphex's WIN32 branch referencing _tm/now removed.  NB: after a fork() the child inherits the cached tid.
**	14-AUG-2026	RRL	V.01-26 : __util$pattern_match() rewritten from the recursive matcher to the iterative one, O(|s|*|p|), no recursion.
**	14-AUG-2026	RRL	V.01-26ECO1 : s_msgcmp, s_util$prefix, s_util$facname brought to the house routine-body template.  Layout only.
**	29-AUG-2026	RRL	V.01-27 : Added $LOG_FAO (__util$log_fao()/__util$logd_fao()): the FAO twin of $LOG.  tests/test_log_fao.c.
**	31-AUG-2026	RRL	V.01-28 : The facility name is stamped into every EMSG_RECORD (trailing facname) by __util$inimsg(); s_util$facname() is gone.
**	 1-SEP-2026	RRL	V.01-29 : __util$pattern_match() accepts '?' as an alias of '%' (a literal '?' is a wildcard from now on).
**	10-SEP-2026	RRL	V.01-30 : Added __util$base64()/__util$unbase64() (RFC 4648, strict decoder).  tests/test_base64.c.
**	11-SEP-2026	RRL	V.01-30ECO1 : Fixed $MSG() in the header - it never masked the facility off; tests/test_status_convention.c pins the layout.
**	19-SEP-2026	RRL	V.01-31 : EMSG_RECORD gained a trailing mnemonic field; putmsg_fao/putmsgd_fao glue it onto the envelope as %FAC-S-MNEMONIC.
**	 3-OCT-2026	RRL	V.01-32 : __util$crc32c() picks its engine on the first call: PCLMULQDQ on x86-64, CRC32 instructions on ARMv8 (AT_HWCAP), else
**				slice-by-8; same IEEE CRC-32; STARLET_CRC32=SOFTWARE forces the tables.  tests/test_crc32.c.
**	 4-OCT-2026	RRL	V.01-33 : Added __util$rotatelogfile(): renames the log to <file>.1 ... <file>.<keep> and reopens on the same descriptor; keep = 0
**				truncates in place; __util$deflog() remembers the file name and closes the previous file.  tests/test_logrotate.c.
**	 6-OCT-2026	RRL	V.01-33ECO1 : The log-record prefix takes the thread id with syscall(SYS_gettid) (the __gettid() wrapper is out under ANDROID).
**	20-OCT-2026	RRL	V.01-33ECO2 : __util$syslog() on Windows: the WSAMSG address cast to LPSOCKADDR (GCC 14).
**	22-OCT-2026	RRL	V.01-33ECO3 : MinGW-w64 cross build from Linux: O_CLOEXEC is O_NOINHERIT, <windows.h> lower case, s___time(), ws2_32 linked.
**	22-OCT-2026	RRL	V.01-33ECO4 : Windows: the log file is opened with FILE_SHARE_DELETE (s_logopen) so that __util$rotatelogfile() can rename it.
**	31-OCT-2026	CLD	V.01-33ECO5 : __util$lookup_key() (utility_routines.h) - the UTIL$K_LOOKUP_ABBREV mode fixed.  tests/test_lookup_key added.
**	31-OCT-2026	CLD	V.01-34 : 1.7.0, defects of the module (tests/test_queue.c, test_strings.c, test_params.c, test_log_misc.c, test_pattern_match.c):
**				pattern_match rewritten from the semantics alone ('*' in the subject is an octet), the log fraction is true milliseconds,
**				STS$M_SYSLOG masked before the severity clamp, __util$syslog() thread-safe without perror()/abort(), __util$inimsg() thread-safe
**				with UTIL$S_INVARG/UTIL$S_DUPFAC, getparams/readconfig strict OPTS$K_INT and unique abbreviations, faohex <outlen> may be NULL.
**	31-OCT-2026	CLD	V.01-34ECO1 : 1.7.1 : the log routines return STS$K_ERROR for an undefined severity (5..7) and mark a bad FAO status of a text with " [FAO <mnemonic>]";
**				__util$deflog() comment; getparams/readconfig: OPTS$K_INT 1/2/8 unsigned, 4/0 signed int32, matching quotes dropped; hex2bin validates (utility_routines.h).
**	01-NOV-2026	CLD	V.01-34ECO2 : 1.7.2 : UTIL$TLS is __declspec(thread) for MSVC only; GCC/Clang - MinGW included - get _Thread_local (C11) or __thread.
**				MinGW GCC ignores __declspec(thread) ("'thread' attribute directive ignored"): the time/tid cache of s_util$prefix() was one for
**				all the threads - records got the tid of the first thread which had logged, the cached date-time string could tear.
**	26-NOV-2026	RRL	V.01-34ECO03 : 1.8.1 : Darwin (macOS, iOS): the thread id of the log prefix through __gettid() - pthread_threadid_np(), not the deprecated
**				syscall(SYS_thread_selfid).
**	28-NOV-2026	CLD	V.01-34ECO04 : 1.9.1 : __util$getmsg() hands bsearch() a key of the type s_msgcmp() reads - an EMSG_RECORD with only
**				.sts set - instead of the address of the 4-octet <sts> read as an EMSG_RECORD (Clang UBSan: "insufficient space for
**				an object of type EMSG_RECORD", test_putmsg_fao, test_log_misc).  The order and the severity-independent lookup are unchanged.
**	29-NOV-2026	RRL	V.01-34ECO05 : 1.9.2 (TheWorks 48-121), utility_routines.h: $ISINRANGE/$ISINRANGE2 compare 64-bit images of the operands,
**				each with its own sign (__util$isinrange64()), instead of cutting them to int; int operands give the same results.
**				__util$trim() passes isspace() an unsigned char and checks the length before it reads.  tests/test_strings.c.
**	29-NOV-2026	RRL	V.01-34ECO06 : 1.9.2, utility_routines.h: $MIN, $MAX and $RANGE compare 64-bit images of the operands, each with
**				its own sign (__util$min64(), __util$max64(), __util$range64()), instead of cutting them to int; the result has
**				the type of "a < b ? a : b" (int for int operands, the same values); a non-integer operand is refused at compile
**				time.  The calls of the library give the same values: their operands
**				stay in the int range.  tests/test_strings.c, tests/test_minmax_types.c.
**	29-NOV-2026	RRL	V.01-34ECO07 : 1.9.2 (TheWorks todo of 29-NOV-2026): __util$readconfig() took a read error of the file
**				for its end - fgets() returned NULL, ferror() was not asked - and returned the status of the part
**				read.  The lines are read by s_util$cfgline(): a read error is logged with the file name, the line
**				and errno and the routine returns STS$K_ERROR; a line which holds a NUL octet is refused with a
**				message (it was cut at the NUL, or, longer than the buffer, split into lines).  tests/test_readconfig.c.
**	30-NOV-2026	RRL	V.01-34ECO08 : 1.9.2 (TheWorks todo of 30-NOV-2026), utility_routines.h: the spin lock waits on an atomic
**				load of the lock word (it was a plain read, a data race), takes the lock with an acquire exchange and
**				releases it with a release store; ENTRY.queue and __QUEUE.count are relaxed atomics; $QUECOUNT.
**				This module's code is unchanged.  tests/test_queue_mt.c.
**	 1-DEC-2026	RRL	V.01-34ECO09 : 1.9.3, utility_routines.h: __util$lockspin() gives up when its tries run out (it waited
**				forever for a lock that stayed held); the insertions claim ENTRY.queue under the lock of their queue
**				with a compare and exchange (two insertions of one free entry at once could both link it); the
**				removals release ENTRY.queue, the claim acquires it.  This module's code is unchanged.
**				tests/test_queue_mt.c, parts 3 to 5.
**	 1-DEC-2026	RRL	V.01-34ECO10 : 1.9.4: the default NOMSG text passes the message number as unsigned/int, as its
**				format says (MinGW-w64 -Wformat: $MSG() is unsigned long).  utility_routines.h: the MinGW-w64
**				time by GetSystemTimeAsFileTime(), QUEUE_INITIALIZER with SRWLOCK_INIT on Windows, __util$fill
**				in int bounds.
**	 1-DEC-2026	RRL	V.01-34ECO11 : 1.9.5: __util$strstr() checks its arguments before s2 + 1 (pointer arithmetic on
**				a NULL s2 was undefined behaviour; the results are the same).  __util$out() does not clear its
**				1 KB stack buffer on every call.  tests/test_strings.c.
**	 3-DEC-2026	RRL	V.01-34ECO12 : 1.9.6: the Windows code is chosen by _WIN32, not WIN32 (the pragmas,
**				localtime_s, the operator messages, ftruncate), as in utility_routines.h (TheWorks 49-61).
**	 3-DEC-2026	RRL	V.01-34ECO13 : 1.9.7: the child of a fork() puts its own thread id into the log prefix: the first record of
**				a process registers s_util$tid_reset() with pthread_atfork(), which clears the cached id in the child
**				(TheWorks 49-67: a BATCH job child logged batchd's pid).  spaces[] of __util$trace() has room for the NUL of
**				its literal (GCC 15 -Wunterminated-string-initialization, MSYS2 CI; TheWorks 49-69).
**	 4-DEC-2026	RRL	V.01-34ECO14 : 1.9.11: the messages of __util$deflog() and __util$rotatelogfile() are $LOG_FAO, not bare $LOG (TheWorks 49-89).
**	 7-DEC-2026	RRL	V.01-35 : 1.10.0 (TheWorks 50-3, stages 0 and 1): the log output off the hot path.
**				Stage 0: a write of a record which fails (or is short and then fails) is no longer dropped silently -
**				s_util$logwrite() continues a short write, counts the records and octets not written with the first and the
**				last errno and time, and after the next record written puts one summary record %UTILS-W-LOGWRERR; a record
**				cut to fit its buffer is always marked (" [FAO BUFOVF]" when the envelope and the FAO body did not fit
**				together - unmarked up to 1.9.11 - " [BUFOVF]" for $LOG, $PUTMSG, $TRACE, __util$out()); __util$out() no
**				longer puts the NUL of vsnprintf() into a cut line.
**				Stage 1: the log ring, opt-in by __util$logring_init(): the record text is formatted at the call into an
**				in-process ring with its event time (CLOCK_REALTIME), thread id, condition and a 64-bit sequence number; the
**				prefix is rendered at the output; __util$logdrain() writes without blocking (send(MSG_DONTWAIT) for a socket,
**				a non-blocking description of our own or POLLOUT + PIPE_BUF for a pipe or a terminal), __util$logflush()
**				with a time limit, __util$logfd(), __util$logstat(), __util$logring_end().  A full ring: ERROR/FATAL wait
**				for room (a limit), the rest are counted and reported by %UTILS-W-LOGLOST at the gap.  FATAL and the exit
**				flush everything; the child of a fork() drops the parent's records.  s_util$prefix() is split into
**				s_util$gettid() and s_util$pfxrender(); the routines start a record by s_util$logbegin() and end it by
**				s_util$logsink().  tests/test_logring.c.
**	 7-DEC-2026	RRL	V.01-35 (cont., the review of 1.10.0): what is behind the log descriptor (device, inode, type,
**				non-blocking mode) is checked before every write of the ring, for every kind; a pipe, FIFO or terminal
**				is written in pieces of at most PIPE_BUF cut at record ends also in non-blocking mode; a line torn by a
**				failed write is ended ("\n") before the next record written; the write-failure summary is a ring
**				record (its sequence number in order); the child of a fork() forgets the failed writes of the parent
**				(s_util$wfchild(), also with the ring off); s_ring.stuck is atomic; a wait for room holds the output
**				lock for each write-out only, __util$logdrain() does not wait for another drainer, __util$logstat()
**				takes the input lock only; __util$logring_end() keeps the records lost apart from the failed writes;
**				the loss record has room for its longest text (names over 63 octets cut with '~'); s_util$logsink()
**				(void) a_ev on Windows.
**	 7-DEC-2026	RRL	V.01-35 (cont., the owner's decision of 07-DEC-2026 and the second review): ERROR and FATAL
**				are synchronous (s_ring$syncerr: all before them goes out first, under the output lock, in order);
**				the ring holds the finished lines, the prefix is rendered at the store (deferred formatting is dropped);
**				the crash dump (s_crash$handler: SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT on an alternate stack,
**				async-signal-safe, %UTILS-F-LOGCRASH, then the program's action); STARLET_LOGRING=OFF (UTIL$_LOGOFF);
**				datagram sockets get one record per send(); a record in part to an object which was replaced goes
**				whole to the new one; the "\n" of a torn line goes with the next record (writev); UTIL$LOGSTAT
**				ringfail/ringfailoctets; the long names of the loss record keep their identity.
**	 8-DEC-2026	RRL	V.01-35 (cont., the reviews 3 to 5 and the owner's decision of 08-DEC-2026 - "no piles of code
**				that hide the logic"): the crash dump only on a fatal path (the default action, a really faulting
**				SIG_IGN, SIGABRT without a handler); a handler of the program is called plainly, with no dump - it may
**				call the new __util$logcrash(); after a dump the ring is closed for good (synchronous log,
**				UTIL$_LOGCLOSED, UTIL$LOGSTAT.closed/dumped/dumpoctets); <olock> a mutex with an owner hint; no
**				recovery after a dump.  Kept: the dump never waits past exitms on a pipe, terminal or socket (own
**				non-blocking descriptor, PIPE_BUF pieces, MSG_DONTWAIT), SIGPIPE ignored meanwhile, one record per
**				datagram, the records checked, the alternate stack only where none is set and
**				__util$logring_thread(); __util$logring_end() takes the ring down only after s_crashing NONE -> ENDING
**				(a dump which started first: the ring is never freed); a write-out goes up to the end seen at its start.
**	 8-DEC-2026	RRL	V.01-35 (cont., the sixth review): the dump walks over a PAD shorter than a header at the end of
**				the ring; the exit handler turns the ring off after its flush (later records synchronous); a FATAL record
**				waits one exit limit; a change of O_NONBLOCK alone does not resend a record started on the descriptor;
**				a datagram socket which refuses a record loses only that record.  tests/test_logring_dgfail.c.
**	 8-DEC-2026	RRL	V.01-35 (cont., the seventh review): the exit handler counts what its flush left (s_ring$leftovers,
**				shared with __util$logring_end(); ringfail, LOGWRERR at once if the log takes it); an ERROR waiting
**				for its record and a flush see what was left; the dump counts the rest after an unsound
**				record of the output buffer; s_ring$closed() is not true while __util$logring_end() works; the times of
**				synchronous records after the ring do not go back; the fork lock flag is per thread.
**	 9-DEC-2026	RRL	V.01-35 (cont., the eighth review): exit() from a signal handler which interrupted a log call is not
**				supported (as siglongjmp(); _exit() there, __util$logcrash() before it for a fatal signal) - the per-thread
**				lock depth and the owner hint of <lock> are gone, the exit handler simply takes the locks;
**				__util$logflush() and __util$logring_end() return UTIL$_LOGWRERR when a part was counted as not written
**				meanwhile; __util$logring_end() after the exit handler left records: UTIL$_LOGTMO; the wait of an
**				ERROR/FATAL is measured on CLOCK_MONOTONIC; a descriptor not open for writing is not opened again
**				through /proc; the dump counts the records of the output buffer past its table.
**	 9-DEC-2026	RRL	V.01-35 (cont., the ninth review and the owner's decision "simplify"): the names in LOGLOST are
**				only cut to the field (no CRC, no '~': two long names with the same start may merge); logring_end keeps
**				UTIL$_LOGWRERR after the exit handler, and returns it for a write which failed in its last pass; the
**				dump counts the rest past the table once.
**	 9-DEC-2026	RRL	V.01-35 (cont., the tenth review): logring_end checks a failed write also when another ender
**				switched the ring off meanwhile; the dump's rest past the table is not counted when stgw > stgn.
**	 9-DEC-2026	RRL	V.01-35ECO01: SIGTRAP is a fatal signal of the dump too (__builtin_trap() on aarch64 raises it,
**				and its default action is a core dump like the others); after the dump a SIGTRAP is always raised
**				again - an x86 int3 has moved past the instruction, a return would let the program go on (critic 11).
**
**	29-DEC-2026	CLD	V.01-36: the stack of a logger. __util$putmsg_fao(), __util$putmsgd_fao(), __util$log_fao(),
**				__util$logd_fao() run FAO straight into the record buffer, right after the envelope (was: into a
**				body[UTIL$SZ_OUTBUF] of its own, then copied): 2 KB less of every frame, the same text of the record;
**				what does not fit is cut by FAO itself and marked BUFOVF (FAO keeps its first error: a BADDIR or NOPRM
**				past the cut is now shown as BUFOVF). The SYSLOG copy of __util$log[d]_fao() is the body as it is in
**				the record (its marker too). UTIL$SZ_OUTBUF (2048) may be given before (#ifndef, 128 .. 65535: a small
**				target, ESP32). The buffers of the loss record of the ring (s_ring$lossput(), s_ring$lossbody()) are
**				static - all their callers hold the lock of the ring: 2.7 KB less on that path.
**
**	29-DEC-2026	CLD	V.01-36ECO01: the log ring on macOS (seen on macOS 12 Intel and 15 arm64; the logring test hung for
**				hours in the macos CI job since 1.10). send(MSG_DONTWAIT) to a blocking AF_UNIX stream socket waits
**				there for room for all of it: on Darwin a blocking stream socket is written after poll() said
**				POLLOUT, at most SO_SNDLOWAT octets at a time (the room poll() promises); the crash dump sets it
**				non-blocking (put back after), as a pipe without a descriptor of its own. ENOBUFS of a datagram
**				socket (Darwin: a full AF_UNIX receiver, where Linux says EAGAIN) is tried again 1 ms later,
**				UTIL$K_NOBUFSMAX times, then the record is dropped as refused (was: dropped at once); the crash
**				dump tries it again 1 ms later until its time limit. Linux keeps dropping it at once.
**				s_crash$altfree() frees an alternate stack only when it is not the thread's any more: after a
**				siglongjmp() out of the crash handler Darwin refuses to take it off (EPERM) and it was freed while
**				registered - the next signal killed the process with SIGILL. Darwin gives a SIGBUS sent by
**				kill()/raise() si_code 2 (SIGTRAP: 1), as a fault: the crash handler raises the signal again in every
**				case there (after a fault it waits and kills before the instruction runs again); a SIGBUS or
**				SIGTRAP sent to a program which ignores it is taken as a fault there.
*/


#ifdef	_WIN32
#define _CRT_SECURE_NO_WARNINGS	1
#define	WIN32_LEAN_AND_MEAN

#include	<winsock2.h>
#include	<windows.h>
#include	<ws2tcpip.h>

#include	<sys/timeb.h>
#include	<io.h>
#endif

#include	<stddef.h>
#include	<stdint.h>
#include	<stdio.h>
#include	<stdarg.h>
#include	<time.h>
#include	<ctype.h>
#include	<string.h>
#include	<stdlib.h>
#include	<errno.h>
#include	<ctype.h>
#include	<sys/types.h>
#include	<sys/stat.h>
#include	<fcntl.h>
#if	defined(_WIN32) && !defined(O_CLOEXEC)
#define	O_CLOEXEC	O_NOINHERIT	/* the log file is not handed to child processes - the Windows spelling */
#endif


#ifdef  ANDROID
#include	<android/log.h>
#endif


#ifndef	UTIL$SZ_OUTBUF						/* A small target may take less (ESP32: 512): one log record	*/
#define	UTIL$SZ_OUTBUF	2048					/* is at most this long, it is on the stack of every logger	*/
#endif

#if	(UTIL$SZ_OUTBUF < 128) || (UTIL$SZ_OUTBUF > 65535)		/* s_util$faomark() needs room for its marker,	*/
#error	"UTIL$SZ_OUTBUF must be 128 .. 65535"				/* a FAO descriptor length is 16 bits		*/
#endif

#ifndef	_WIN32
#include	<unistd.h>
#include	<sys/uio.h>				/* writev(): the "\n" of a torn line with the record	*/
//#include	<execinfo.h>
#include	<arpa/inet.h>
#include	<syslog.h>

#define	UTIL$T_PID_FMT	"%6d "
#include	<sched.h>

#elif	_WIN32
	#define	gettid()	GetCurrentThreadId()
	//#define	gettid()	GetCurrentProcessId()
	#define	UTIL$T_PID_FMT	"%6d "
#else
	#define	gettid()	(0xDEADBEEF)
#endif

#define	TIMSPECDEVIDER	1000000L	/* Converts timespec's nanoseconds to milliseconds, on every platform	*/

/* Once-only initialisation and a short lock without a thread library: the state words are accessed atomically */
#ifdef	_WIN32
#define	UTIL$ATOMIC_LOAD(p)		(*(volatile long *) (p))
#define	UTIL$ATOMIC_STORE(p, v)		InterlockedExchange((volatile long *) (p), (v))
#define	UTIL$ATOMIC_CAS(p, old, new)	(InterlockedCompareExchange((volatile long *) (p), (new), (old)) == (old))
#define	UTIL$ATOMIC_YIELD()		Sleep(0)
#else
#define	UTIL$ATOMIC_LOAD(p)		__atomic_load_n((p), __ATOMIC_ACQUIRE)
#define	UTIL$ATOMIC_STORE(p, v)		__atomic_store_n((p), (v), __ATOMIC_RELEASE)
#define	UTIL$ATOMIC_CAS(p, old, new)	({ long l_exp = (old); __atomic_compare_exchange_n((p), &l_exp, (new), 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); })
#define	UTIL$ATOMIC_YIELD()		sched_yield()
#endif

#ifndef	__TRACE__
#define		__TRACE__	/* Enable $TRACE facility macro				*/
#endif

#include	"utility_routines.h"
#include	"starlet.h"					/* FAO service for the _FAO message variants	*/


#ifndef	_WIN32
	#pragma	GCC diagnostic push

	#pragma GCC diagnostic ignored  "-Wformat"
	#pragma GCC diagnostic ignored  "-Wunused-result"
	#pragma GCC diagnostic ignored  "-Wunused-value"
#endif

#ifdef _WIN32

#ifndef	STDERR_FILENO
#define	STDERR_FILENO	2
#endif

#ifndef	STDIN_FILENO
#define	STDIN_FILENO	0
#endif

#ifndef	STDOUT_FILENO
#define	STDOUT_FILENO	1
#endif


#endif // _WIN32

static int	g_logoutput = STDOUT_FILENO;				/* Default descriptor for default output device		*/
static char	s_logpath [1024];						/* The file __util$deflog() opened, for rotation	*/
static size_t	s_logpathlen;							/* Its length, 0 - the log is not a file		*/
static long	s_logrotating;							/* A rotation is under way (another thread skips)	*/

#ifdef	_WIN32
#define	$LOGROT_CLAIM()		InterlockedExchange(&s_logrotating, 1)
#define	$LOGROT_RELEASE()	InterlockedExchange(&s_logrotating, 0)
#else
#define	$LOGROT_CLAIM()		__atomic_exchange_n(&s_logrotating, 1, __ATOMIC_ACQUIRE)
#define	$LOGROT_RELEASE()	__atomic_store_n(&s_logrotating, 0, __ATOMIC_RELEASE)
#endif



struct sockaddr_in slogsock;						/* SYSLOG Host socket					*/


static EMSG_RECORD_DESC	*emsg_record_desc_root;				/* A root to the message records descriptor		*/
static long	s_msglock;							/* Serialises the registrations (__util$inimsg)		*/

#ifdef	_WIN32
#define	UTIL$PUBLISH(root, dsc)	(MemoryBarrier(), *((EMSG_RECORD_DESC * volatile *) (root)) = (dsc))
#define	UTIL$ROOT()			(MemoryBarrier(), *((EMSG_RECORD_DESC * volatile *) &emsg_record_desc_root))
#else
#define	UTIL$PUBLISH(root, dsc)	__atomic_store_n((root), (dsc), __ATOMIC_RELEASE)
#define	UTIL$ROOT()			__atomic_load_n(&emsg_record_desc_root, __ATOMIC_ACQUIRE)
#endif

/* qsort()/bsearch() comparison of two EMSG_RECORDs: by facility, then by message number (severity bits dropped) */
static	int	s_msgcmp (
		const void	*a_m1,
		const void	*a_m2
		)
{
const EMSG_RECORD *m1 = a_m1, *m2 = a_m2;
int	l_c;


	/*
	 * Compare by facility, then by message number, with the severity bits
	 * dropped. A record is thus found regardless of the severity carried by the
	 * signalled status - one status may be signalled INFO in one place and
	 * WARNING in another from a single record - while records of different
	 * facilities never collide. The severity shown is the caller's ($SEV of the
	 * status). A message number is expected to appear once in a facility's catalogue.
	 */
	l_c = (int) $FAC(m1->sts) - (int) $FAC(m2->sts);
	return	l_c ? l_c : ( (int) $MSG(m1->sts) - (int) $MSG(m2->sts) );
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Initialise a message catalogue: sort the caller's array of message
**	records by code so that __util$getmsg() can binary-search it, and link
**	the descriptor into the active catalogue list.  Thread-safe: the
**	registrations are serialised and the list is published only when the
**	descriptor is complete, so a concurrent __util$getmsg() sees either the
**	old list or the new one.
**
**  FORMAL PARAMETERS:
**
**	msgdsc	Address of the message-records descriptor (array + count)
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Links <msgdsc> into the module-static emsg_record_desc_root list.
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- registered;
**	UTIL$S_INVARG	- <msgdsc> is NULL;
**	UTIL$S_DUPFAC	- a catalogue of this facility is registered already, nothing is changed.
**	Both failures have the low bit clear.
**--
*/
unsigned	__util$inimsg (
		EMSG_RECORD_DESC	*a_msgdsc
		)
{
EMSG_RECORD_DESC *l_md;
unsigned l_i;

	if ( !a_msgdsc )
		return	UTIL$S_INVARG;

	/* One registration at a time: the check for a duplicate and the linking are a single step */
	while ( !UTIL$ATOMIC_CAS(&s_msglock, 0, 1) )
		UTIL$ATOMIC_YIELD();

	/* At first level we try to find the message records descriptor by using facility number */
	for  (l_md = emsg_record_desc_root; l_md; l_md = l_md->link)
		if ( l_md->facno == a_msgdsc->facno)
			{
			UTIL$ATOMIC_STORE(&s_msglock, 0);
			return	UTIL$S_DUPFAC;
			}


	qsort(a_msgdsc->msgrec, a_msgdsc->msgnr, sizeof(EMSG_RECORD), s_msgcmp);

	/* Stamp the facility name into every record, so the signalling routines
	** read it off the found record instead of walking the descriptor list
	** a second time (the descriptor was already walked to FIND the record).
	*/
	for ( l_i = 0; l_i < a_msgdsc->msgnr; l_i++ )
		{
		const char	*l_mn;

		a_msgdsc->msgrec[l_i].facname = a_msgdsc->facname;

		/*  A $XXX_MSGENT table stringises its own code (#a_sts) into this
		**  field at compile time, e.g. "ACST$_CONFOK"; the real mnemonic is
		**  the part after the facility's own "$_" - the invariant every
		**  FAC$_NAME code follows, not merely "after the first underscore".
		**  A caller-built EMSG_RECORD that never set the field is left NULL.
		*/
		if ( a_msgdsc->msgrec[l_i].mnemonic && (l_mn = strstr (a_msgdsc->msgrec[l_i].mnemonic, "$_")) )
			a_msgdsc->msgrec[l_i].mnemonic = l_mn + 2;
		}

	a_msgdsc->link = emsg_record_desc_root;

	/* Publish: the descriptor is complete before the readers can reach it */
	UTIL$PUBLISH(&emsg_record_desc_root, a_msgdsc);

	UTIL$ATOMIC_STORE(&s_msglock, 0);

	return	STS$K_SUCCESS;
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Look up a message record by its condition/message code in the
**	catalogue registered with __util$inimsg(). The facility number selects
**	the descriptor, then the record is found by binary search.
**
**  FORMAL PARAMETERS:
**
**	sts	Condition code / message number to find
**	outmsg	Receives the address of the matching EMSG_RECORD
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Reads the module-static emsg_record_desc_root list.
**
**  RETURN VALUE:
**	STS$K_SUCCESS - <outmsg> holds the found record;
**	condition code otherwise.
**--
*/
unsigned	__util$getmsg	(unsigned sts, EMSG_RECORD **outmsg )
{
unsigned	facno;
EMSG_RECORD_DESC *msgdsc;
EMSG_RECORD *msgrec, l_key;

	/* At first level we try to find the message records descriptor by using facility number */
	facno = $FAC(sts);
	for  (msgdsc = UTIL$ROOT(); msgdsc; msgdsc = msgdsc->link)
		if ( msgdsc->facno == facno)
			break;

	if ( !msgdsc )
		return	STS$K_ERROR;		/* RNF - Record-Not-Found */

	/* We found message records descriptor for the facility,
	 * so we can try to find the message record with the given <msgno>
	 */
	l_key.sts = (int) sts;			/* The only field s_msgcmp() reads: the key must be an EMSG_RECORD, not the bare <sts> */

	if ( !(msgrec = bsearch(&l_key, msgdsc->msgrec, msgdsc->msgnr, sizeof(EMSG_RECORD), s_msgcmp)) )
		return	STS$K_ERROR;		/* RNF */

	*outmsg = msgrec;

	return	STS$K_SUCCESS;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Format a catalogue message by its condition/message code (looked up via
**	__util$getmsg()) together with any FAO/printf-style arguments, and write
**	the result to the current log destination.
**
**  FORMAL PARAMETERS:
**
**	sts	Condition/message code selecting the catalogue record
**	...	Arguments for the message text, per its format
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Reads the message catalogue; writes to the log destination.
**
**  RETURN VALUE:
**	The <sts> argument, so the call may be used in a return statement.
**--
*/

static const char s_severity[STS$K_MAX]= { 'W', 'S', 'E', 'I', 'F', '?', '?', '?'};
/* Reduce a severity argument to the one to be logged: STS$M_SYSLOG masked off, severity field taken, beyond STS$K_FATAL - STS$K_UNDEF */
static unsigned	s_util$sev (
		unsigned	a_sev
		)
{
	a_sev = $SEV(a_sev & ~STS$M_SYSLOG);

	return	(a_sev > STS$K_FATAL) ? STS$K_UNDEF : a_sev;
}

/* The value the log routines return: the severity; STS$K_ERROR for an undefined one (5..7) - a caller error, never a success-looking odd value */
static inline unsigned	s_util$sevrc (
		unsigned	a_sev
		)
{
	return	(a_sev == STS$K_UNDEF) ? STS$K_ERROR : a_sev;
}

/*
 * The FAO status of a record text that was not formatted cleanly (a typo in a control string): a short visible marker " [FAO <mnemonic>]"
 * (or " [FAO 0x<status>]" for another status) is appended to the record, which is written anyway.  Returns the new record length.
 */
static int	s_util$faomark (
		char *		a_out,
		int		a_olen,
		int		a_fasts
		)
{
const char *	l_mn;
char		l_buf [24];

	if ( 1 & a_fasts )
		return	a_olen;

	switch ( a_fasts )
		{
		case FAO$K_BADDIR:	l_mn = "BADDIR";	break;
		case FAO$K_NOPRM:	l_mn = "NOPRM";		break;
		case FAO$K_FLDOVF:	l_mn = "FLDOVF";	break;
		case FAO$K_BUFOVF:	l_mn = "BUFOVF";	break;
		default:		l_mn = NULL;
		}

	if ( l_mn )
		snprintf(l_buf, sizeof(l_buf), " [FAO %s]", l_mn);
	else	snprintf(l_buf, sizeof(l_buf), " [FAO 0x%X]", (unsigned) a_fasts);

	/* The marker wins over the tail of a full record */
	a_olen = $MIN(a_olen, UTIL$SZ_OUTBUF - 1 - (int) sizeof(l_buf));
	memcpy(a_out + a_olen, l_buf, strlen(l_buf));

	return	a_olen + (int) strlen(l_buf);
}

static const char s_defmsgfao[] = {"%%NONAME-%c-NOMSG, Message number: %08X [fac: %#x/%d, sev: %#x/%d, msgno: %#x/%d]"};

/*
 * Thread-local storage of the prefix cache. __declspec(thread) is MSVC's: GCC (MinGW) ignores it with a warning only,
 * so the platform does not decide here, the compiler does.
 */
#if defined(_MSC_VER)
#define	UTIL$TLS	__declspec(thread)
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#define	UTIL$TLS	_Thread_local
#else
#define	UTIL$TLS	__thread
#endif

/* The date-time text of one second, "DD-MM-YYYY HH:MM:SS.", reformatted only when the second changes */
typedef struct util_pfxcache_t {
	time_t		sec;			/* The second <datim> holds, (time_t) -1 - none yet	*/
	char		datim [20];		/* "DD-MM-YYYY HH:MM:SS."				*/
} UTIL$PFXCACHE;

#define	UTIL$K_PFXMAX	64			/* The longest prefix: 20 + 6 + 1 + 10 + 1 + "#" + 20 + 1, rounded up	*/

static UTIL$TLS unsigned s_util$tid;		/* The thread id of the log prefix, 0 - not fetched yet	*/
#ifndef	_WIN32
static UTIL$TLS char	s_util$tkeyv;		/* Its address: a key of the thread, unique among the live ones, valid in a signal handler	*/

static inline uintptr_t	s_util$tkey (void)
{
	return	(uintptr_t) &s_util$tkeyv;
}
#endif
static UTIL$TLS UTIL$PFXCACHE s_util$pfxc = { (time_t) -1, {0} };	/* The prefix cache of the synchronous output	*/
#ifndef	_WIN32
static long	s_util$tzoff;			/* Atomic: the offset of the local time of the last prefix, s (for LOGCRASH)	*/
#endif

#ifndef	_WIN32
/*
 * The child of a fork() is one thread, a copy of the forking one with its cached id: forget it there, the next record fetches
 * the child's own id; and the stage-0 counters of failed writes are the parent's.  Registered once per process by
 * s_util$gettid() (the first record, or the first failed write); the child inherits the registration.
 */
static	void	s_util$wfchild (void);

static void	s_util$tid_reset (void)
{
	s_util$tid = 0;
	s_util$wfchild ();				/* The failed writes counted are the parent's (stage 0)	*/
}
#endif

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The thread id of the caller for the log prefix, fetched once per thread.
**
**  IMPLICIT INPUTS/OUTPUTS:
**	The per-thread cache s_util$tid.
**
**  SIDE EFFECTS:
**	The first call of a process registers s_util$tid_reset() with pthread_atfork(): the child of a
**	fork() fetches its own thread id again (before 1.9.7 it kept the parent's in its records).
**	The first record of a process must not be written from inside a pthread_atfork() handler of
**	another library: pthread_atfork() is called then, and glibc holds its handler lock during a fork().
**
**  COMPLETION STATUS:
**	The thread id.
**--
*/
static	unsigned	s_util$gettid (void)
{
	if ( s_util$tid )
		return	s_util$tid;

#ifdef	_WIN32
	s_util$tid = (unsigned) gettid ();
#else
	{
	static long s_atfork;			/* 0 - not registered, 1 - being registered, 2 - s_util$tid_reset() is registered	*/
	long	l_af;

	/* Once per process: the first thread registers, another one waits until it is done - a thread which forked
	** while the registration was not finished would leave its child with the cached id.  A failed registration
	** (ENOMEM) is tried again by the next thread.
	*/
	while ( 2 != (l_af = UTIL$ATOMIC_LOAD(&s_atfork)) )
		{
		if ( !l_af && UTIL$ATOMIC_CAS(&s_atfork, 0, 1) )
			{
			UTIL$ATOMIC_STORE(&s_atfork, pthread_atfork (NULL, NULL, s_util$tid_reset) ? 0 : 2);
			break;
			}

		UTIL$ATOMIC_YIELD();
		}
	}

#if	defined(__APPLE__) || defined(__OSX__)
	s_util$tid = (unsigned) __gettid ();		/* pthread_threadid_np() (utility_routines.h): syscall() is deprecated on Darwin */
#else
	s_util$tid = (unsigned) syscall (SYS_gettid);	/* glibc, musl and Bionic alike: __gettid() is hidden under ANDROID */
#endif
#endif

	return	s_util$tid;
}

/* The decimal digits of <a_val>, most significant first, into <a_out>; returns their number */
static	int	s_util$dec (
		char		*a_out,
		uint64_t	a_val
		)
{
char	l_tmp [24];
int	l_k = 0, l_n = 0;

	do	{
		l_tmp[l_k++] = (char) ('0' + a_val % 10);
		a_val /= 10;
		}
	while ( a_val );

	while ( l_k )
		a_out[l_n++] = l_tmp[--l_k];

	return	l_n;
}

/* The length of the prefix s_util$pfxrender() writes for thread <a_tid> without the options: "DD-MM-YYYY HH:MM:SS.mmm " + %6u + " " */
#ifndef	_WIN32
static inline int	s_util$pfxlen (
		unsigned	a_tid
		)
{
char	l_tmp [24];
int	l_k = s_util$dec(l_tmp, a_tid);

	return	20 + 3 + 1 + ((l_k < 6) ? 6 : l_k) + 1;
}
#endif	/* _WIN32: only the POSIX log ring and its records use it */

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Render the log-record prefix "DD-MM-YYYY HH:MM:SS.mmm <tid> " of a given time and thread.  The date-time up to
**	the '.' comes from <a_cache> while the second is the same.  With UTIL$M_LOGRING_USEC the fraction has six digits
**	(microseconds) instead of three; with UTIL$M_LOGRING_SEQ the sequence number follows the thread id as "#<seq> ".
**
**  FORMAL PARAMETERS:
**
**	a_out	- address of the output buffer, at least UTIL$K_PFXMAX octets
**	a_ts	- the time of the record
**	a_tid	- the thread id
**	a_cache	- the date-time cache to use (per thread, or the writer's own)
**	a_flags	- UTIL$M_LOGRING_USEC, UTIL$M_LOGRING_SEQ or 0
**	a_seq	- the sequence number, for UTIL$M_LOGRING_SEQ
**
**  COMPLETION STATUS:
**	Length of the prefix written to <a_out>, octets.
**--
*/
static	int	s_util$pfxrender (
		char		*a_out,
	const struct timespec	*a_ts,
		unsigned	a_tid,
		UTIL$PFXCACHE	*a_cache,
		unsigned	a_flags,
		uint64_t	a_seq
		)
{
unsigned l_val;
int	l_n, l_k, l_pad, l_dig;
char	l_tmp [24];

	if ( a_ts->tv_sec != a_cache->sec )	/* A new second - reformat the cached date-time part */
		{
		struct tm l_tm;
		char	*l_d = a_cache->datim;

#ifdef	_WIN32
		localtime_s (&l_tm, (time_t *) &a_ts->tv_sec);
#else
		localtime_r ((time_t *) &a_ts->tv_sec, &l_tm);
		__atomic_store_n (&s_util$tzoff, (long) l_tm.tm_gmtoff, __ATOMIC_RELAXED);	/* A change of DST is seen at the next second	*/
#endif
		l_d[0] = (char) ('0' + l_tm.tm_mday / 10);
		l_d[1] = (char) ('0' + l_tm.tm_mday % 10);
		l_d[2] = '-';
		l_d[3] = (char) ('0' + (l_tm.tm_mon + 1) / 10);
		l_d[4] = (char) ('0' + (l_tm.tm_mon + 1) % 10);
		l_d[5] = '-';
		l_val = (unsigned) (1900 + l_tm.tm_year);
		l_d[6] = (char) ('0' + l_val / 1000);
		l_d[7] = (char) ('0' + (l_val / 100) % 10);
		l_d[8] = (char) ('0' + (l_val / 10) % 10);
		l_d[9] = (char) ('0' + l_val % 10);
		l_d[10] = ' ';
		l_d[11] = (char) ('0' + l_tm.tm_hour / 10);
		l_d[12] = (char) ('0' + l_tm.tm_hour % 10);
		l_d[13] = ':';
		l_d[14] = (char) ('0' + l_tm.tm_min / 10);
		l_d[15] = (char) ('0' + l_tm.tm_min % 10);
		l_d[16] = ':';
		l_d[17] = (char) ('0' + l_tm.tm_sec / 10);
		l_d[18] = (char) ('0' + l_tm.tm_sec % 10);
		l_d[19] = '.';

		a_cache->sec = a_ts->tv_sec;
		}

	memcpy (a_out, a_cache->datim, 20);
	l_n = 20;

	/* The fraction, zero-filled: milliseconds 000...999 as %03u did, or microseconds 000000...999999 */
	if ( a_flags & UTIL$M_LOGRING_USEC )
		{
		l_val = (unsigned) (a_ts->tv_nsec / 1000L);
		l_val = $MIN(l_val, 999999U);
		l_dig = 6;
		}
	else	{
		l_val = (unsigned) (a_ts->tv_nsec / TIMSPECDEVIDER);
		l_val = $MIN(l_val, 999U);
		l_dig = 3;
		}

	l_k = s_util$dec(l_tmp, l_val);
	for ( l_pad = l_k; l_pad < l_dig; l_pad++ )
		a_out[l_n++] = '0';
	memcpy (a_out + l_n, l_tmp, (size_t) l_k);
	l_n += l_k;

	a_out[l_n++] = ' ';

	/* The thread id, right-aligned to six columns as "%6d " did */
	l_k = s_util$dec(l_tmp, a_tid);
	for ( l_pad = 6 - l_k; l_pad > 0; l_pad--)
		a_out[l_n++] = ' ';
	memcpy (a_out + l_n, l_tmp, (size_t) l_k);
	l_n += l_k;

	a_out[l_n++] = ' ';

	if ( a_flags & UTIL$M_LOGRING_SEQ )
		{
		a_out[l_n++] = '#';
		l_n += s_util$dec(a_out + l_n, a_seq);
		a_out[l_n++] = ' ';
		}

	return	l_n;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Format the log-record prefix "DD-MM-YYYY HH:MM:SS.msc <tid> " of the synchronous output: the time now
**	(s___time(), the coarse clock where there is one), the caller's thread id, the per-thread date-time cache.
**
**  FORMAL PARAMETERS:
**
**	a_out	- address of the output buffer, at least UTIL$K_PFXMAX octets
**
**  COMPLETION STATUS:
**	Length of the prefix written to <a_out>, octets.
**--
*/
#ifndef	_WIN32
static	int64_t	s_util$lastns;			/* Atomic: the latest event time a ring record had (ns), 0 - none	*/
#endif

static	int	s_util$prefix (
		char	*a_out
		)
{
struct timespec l_now;
#ifndef	_WIN32
int64_t	l_last;
#endif

	s___time (&l_now);

#ifndef	_WIN32
	/* After the ring (switched off, closed by a dump): the coarse clock may be behind the precise time of the last ring
	** record - the synchronous records do not go back in time before it
	*/
	if ( (l_last = __atomic_load_n (&s_util$lastns, __ATOMIC_RELAXED)) && ((int64_t) l_now.tv_sec * 1000000000LL + l_now.tv_nsec < l_last) )
		{
		l_now.tv_sec = (time_t) (l_last / 1000000000LL);
		l_now.tv_nsec = (long) (l_last % 1000000000LL);
		}
#endif

	return	s_util$pfxrender (a_out, &l_now, s_util$gettid (), &s_util$pfxc, 0, 0);
}

/* The time now, ns since the Epoch: CLOCK_REALTIME, not the coarse clock - the event time of a ring record and of the summaries */
#ifndef	_WIN32
static inline int64_t	s_util$nowns (
		struct timespec	*a_ts
		)
{
#ifdef	_WIN32
	s___time (a_ts);
#else
	clock_gettime (CLOCK_REALTIME, a_ts);
#endif
	return	(int64_t) a_ts->tv_sec * 1000000000LL + a_ts->tv_nsec;
}
#endif	/* _WIN32: only the POSIX log ring and its records use it */

/* "DD-MM-YYYY HH:MM:SS.uuuuuu" of a time in ns since the Epoch, for the texts of the summary records; returns the length */
static	int	s_util$tmtext (
		char		*a_out,
		int64_t		a_ns
		)
{
struct timespec l_ts;
UTIL$PFXCACHE	l_cache = { (time_t) -1, {0} };

	l_ts.tv_sec = (time_t) (a_ns / 1000000000LL);
	l_ts.tv_nsec = (long) (a_ns % 1000000000LL);

	return	s_util$pfxrender (a_out, &l_ts, 0, &l_cache, UTIL$M_LOGRING_USEC, 0) - 8;	/* without " <tid> ": "     0 " is 8 octets */
}



/*
 * Stage 0 of TheWorks 50-3: the failed writes of the log are counted, never dropped silently.  A write() which fails, or
 * writes a record in part and then fails, adds the record to s_wfail; after the first record which goes out after that,
 * one summary record (UTIL$_LOGWRERR) gives the exact count, octets, the first and the last errno and time.  The summary
 * is built by the writer itself, not through $PUTMSG; when it does not go out, its counts stay for the next one.
 * A line left without its end by a record written in part is ended ("\n") before the next record written, whatever it is.
 */
typedef struct util_wfail_t {
	uint64_t	recs;			/* Records not written (in full)				*/
	uint64_t	octets;			/* Their octets not written					*/
	uint64_t	seq1, seq2;		/* The first and the last sequence number (ring records only)	*/
	int64_t		ns1, ns2;		/* The time of the first and of the last failure		*/
	int		err1, err2;		/* errno of the first and of the last failure			*/
	int		hasseq;			/* seq1/seq2 are set						*/
} UTIL$WFAIL;

#define	UTIL$K_WFBODY	384			/* The body of a write-failure summary, at most		*/

static	long		s_wflock;		/* The spin lock of s_wfail and of the totals			*/
static	long		s_wfpend;		/* Atomic: s_wfail holds failures not summarised yet		*/
static	long		s_wfbusy;		/* Atomic: one summary is under way (built, in the ring, being written)	*/
static	long		s_wftorn;		/* Atomic: the log has a line without its end			*/
static	UTIL$WFAIL	s_wfail;
static	uint64_t	s_wftot_recs, s_wftot_octets, s_wftot_sums;	/* Totals for __util$logstat()		*/

static	void	s_util$wflock (void)
{
	while ( !UTIL$ATOMIC_CAS(&s_wflock, 0, 1) )
		UTIL$ATOMIC_YIELD();
}

static	void	s_util$wfunlock (void)
{
	UTIL$ATOMIC_STORE(&s_wflock, 0);
}

#ifndef	_WIN32
/*
 * The child of a fork(): the failures counted are the parent's (it reports them itself), and the locks may have been held
 * by a thread which is not in the child.  Called by s_util$tid_reset(), registered by the first s_util$gettid().
 */
static	void	s_util$wfchild (void)
{
	memset (&s_wfail, 0, sizeof(s_wfail));
	s_wftot_recs = s_wftot_octets = s_wftot_sums = 0;
	UTIL$ATOMIC_STORE(&s_wfpend, 0);
	UTIL$ATOMIC_STORE(&s_wfbusy, 0);
	UTIL$ATOMIC_STORE(&s_wftorn, 0);
	UTIL$ATOMIC_STORE(&s_wflock, 0);
}
#endif

#ifndef	_WIN32
static	long	s_util$ringon (void);
#endif

/* The time of a failure, ns since the Epoch: the clock of the record prefixes - CLOCK_REALTIME with the ring, s___time() without */
static	int64_t	s_util$evtime (void)
{
struct timespec l_ts;

#ifndef	_WIN32
	if ( s_util$ringon () )
		return	s_util$nowns (&l_ts);
#endif
	s___time (&l_ts);

	return	(int64_t) l_ts.tv_sec * 1000000000LL + l_ts.tv_nsec;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Count records which were not written to the log.
**
**  FORMAL PARAMETERS:
**
**	a_recs	- the number of records
**	a_oct	- their octets not written
**	a_err	- errno of the failure (0 - write() wrote nothing and gave no error)
**	a_torn	- 1: a part of the last record went out, its line has no end
**	a_seq1, a_seq2 - the sequence numbers of the records, when a_hasseq
**	a_hasseq - 1: the records are ring records with sequence numbers
**
**  IMPLICIT OUTPUTS:
**	s_wfail, s_wfpend, s_wftorn, the totals.
**--
*/
static	void	s_util$wfadd (
		uint64_t	a_recs,
		uint64_t	a_oct,
		int		a_err,
		int		a_torn,
		uint64_t	a_seq1,
		uint64_t	a_seq2,
		int		a_hasseq
		)
{
int64_t	l_ns = s_util$evtime ();

	(void) s_util$gettid ();			/* The fork() handler of these counters is registered with it	*/

	s_util$wflock ();

	if ( !s_wfail.recs )
		{
		s_wfail.ns1 = l_ns;
		s_wfail.err1 = a_err;
		}

	if ( a_hasseq )
		{
		if ( !s_wfail.hasseq )
			s_wfail.seq1 = a_seq1;
		s_wfail.seq2 = a_seq2;
		s_wfail.hasseq = 1;
		}

	s_wfail.ns2 = l_ns;
	s_wfail.err2 = a_err;
	s_wfail.recs += a_recs;
	s_wfail.octets += a_oct;
	s_wftot_recs += a_recs;
	s_wftot_octets += a_oct;

	UTIL$ATOMIC_STORE(&s_wfpend, 1);

	s_util$wfunlock ();

	if ( a_torn )
		UTIL$ATOMIC_STORE(&s_wftorn, 1);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The text of the write-failure summary of a snapshot of s_wfail, without the prefix:
**	"%UTILS-W-LOGWRERR, <n> record(s) (<o> octets) were not written to the log, errno <e1> first, <e2> last,
**	from <time> to <time>[, seq <a>..<b>]" and <LF>.  Fits UTIL$K_WFBODY whatever the numbers.
**
**  FORMAL PARAMETERS:
**
**	a_out	- the output buffer, UTIL$K_WFBODY octets
**	a_snap	- the snapshot of s_wfail
**
**  COMPLETION STATUS:
**	The length of the text, octets.
**--
*/
static	int	s_util$wfbody (
		char		*a_out,
	const UTIL$WFAIL	*a_snap
		)
{
char	l_t1 [UTIL$K_PFXMAX], l_t2 [UTIL$K_PFXMAX];
int	l_n, l_l1, l_l2;

	l_l1 = s_util$tmtext (l_t1, a_snap->ns1);
	l_l2 = s_util$tmtext (l_t2, a_snap->ns2);

	l_n = snprintf (a_out, UTIL$K_WFBODY - 1,
		"%%UTILS-W-LOGWRERR, %llu record(s) (%llu octets) were not written to the log, errno %d first, %d last, from %.*s to %.*s",
		(unsigned long long) a_snap->recs, (unsigned long long) a_snap->octets, a_snap->err1, a_snap->err2, l_l1, l_t1, l_l2, l_t2);
	l_n = $MIN(l_n, UTIL$K_WFBODY - 2);

	if ( a_snap->hasseq )
		{
		l_n += snprintf (a_out + l_n, (size_t) (UTIL$K_WFBODY - 1 - l_n), ", seq %llu..%llu",
			(unsigned long long) a_snap->seq1, (unsigned long long) a_snap->seq2);
		l_n = $MIN(l_n, UTIL$K_WFBODY - 2);
		}

	a_out[l_n++] = '\n';

	return	l_n;
}

/* Take the failures counted so far for a summary (the caller holds s_wfbusy): s_wfail starts again from zero */
static	void	s_util$wftake (
		UTIL$WFAIL	*a_snap
		)
{
	s_util$wflock ();

	*a_snap = s_wfail;
	memset (&s_wfail, 0, sizeof(s_wfail));
	UTIL$ATOMIC_STORE(&s_wfpend, 0);

	s_util$wfunlock ();
}

/* The summary of <a_snap> did not go out: its failures go back in front of those counted since, for the next summary */
static	void	s_util$wfback (
	const UTIL$WFAIL	*a_snap
		)
{
	if ( !a_snap->recs )
		return;

	s_util$wflock ();

	if ( s_wfail.recs )
		{
		s_wfail.ns1 = a_snap->ns1;
		s_wfail.err1 = a_snap->err1;

		if ( a_snap->hasseq )
			{
			if ( !s_wfail.hasseq )
				s_wfail.seq2 = a_snap->seq2;
			s_wfail.seq1 = a_snap->seq1;
			s_wfail.hasseq = 1;
			}

		s_wfail.recs += a_snap->recs;
		s_wfail.octets += a_snap->octets;
		}
	else	s_wfail = *a_snap;

	UTIL$ATOMIC_STORE(&s_wfpend, 1);

	s_util$wfunlock ();
}

/* The summary went out */
static	void	s_util$wfdone (void)
{
	s_util$wflock ();
	s_wftot_sums++;
	s_util$wfunlock ();
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Write a whole record to the log descriptor: a short write is continued, EINTR repeated.  With <a_nl>, the "\n"
**	which ends a torn line goes in the same writev() just before the record: it never goes out alone, and nothing of
**	another writer gets between it and the record.  A record which could not be written (in full) is counted
**	(s_util$wfadd), a part of it written leaves the line to be ended; a "\n" which did not go out is wanted again.
**
**  FORMAL PARAMETERS:
**
**	a_fd	- the descriptor
**	a_buf	- the record
**	a_len	- its length, octets
**	a_nl	- 1: put "\n" before the record (the caller took s_wftorn)
**
**  COMPLETION STATUS:
**	1 - written in full, 0 - not (counted).
**--
*/
static	int	s_util$wrall (
		int		a_fd,
	const void		*a_buf,
		size_t		a_len,
		int		a_nl
		)
{
const char *l_p = (const char *) a_buf;
size_t	l_done = 0, l_total = a_len + (size_t) a_nl, l_rec;
ssize_t	l_n;
int	l_err;
#ifndef	_WIN32
struct iovec l_iov [2];
#endif

	while ( l_done < l_total )
		{
#ifndef	_WIN32
		if ( l_done < (size_t) a_nl )
			{
			l_iov[0].iov_base = (void *) "\n";
			l_iov[0].iov_len = 1;
			l_iov[1].iov_base = (void *) l_p;
			l_iov[1].iov_len = a_len;
			l_n = writev (a_fd, l_iov, 2);
			}
		else	l_n = write (a_fd, l_p + (l_done - a_nl), (unsigned) (l_total - l_done));
#else
		l_n = (l_done < (size_t) a_nl) ? write (a_fd, "\n", 1) : write (a_fd, l_p + (l_done - a_nl), (unsigned) (l_total - l_done));
#endif
		if ( (0 > l_n) && (EINTR == errno) )
			continue;

		if ( 0 >= l_n )					/* A failure, or nothing written and no error: do not spin on it	*/
			{
			l_err = l_n ? errno : 0;
			l_rec = (l_done > (size_t) a_nl) ? l_done - a_nl : 0;

			if ( a_nl && !l_done )			/* The torn line is not ended yet	*/
				UTIL$ATOMIC_STORE(&s_wftorn, 1);

			s_util$wfadd (1, a_len - l_rec, l_err, l_rec ? 1 : 0, 0, 0, 0);
			return	0;
			}

		l_done += (size_t) l_n;
		}

	return	1;
}

/* After a record went out in full: write the summary of the failures before it (synchronous output), one thread at a time */
static	void	s_util$wflush (
		int		a_fd
		)
{
UTIL$WFAIL	l_snap;
char		l_out [UTIL$K_PFXMAX + UTIL$K_WFBODY];
int		l_len;
ssize_t		l_n;

	if ( !UTIL$ATOMIC_CAS(&s_wfbusy, 0, 1) )
		return;						/* Another thread writes it			*/

	s_util$wftake (&l_snap);

	if ( l_snap.recs )
		{
		l_len = s_util$prefix (l_out);
		l_len += s_util$wfbody (l_out + l_len, &l_snap);

		/* Not s_util$wrall(): the summary is not a record of the caller and is not counted as one - it stays to be retried */
		while ( (0 > (l_n = write (a_fd, l_out, (unsigned) l_len))) && (EINTR == errno) )
			;

		if ( (ssize_t) l_len == l_n )
			s_util$wfdone ();
		else	{
			if ( l_n > 0 )
				UTIL$ATOMIC_STORE(&s_wftorn, 1);
			s_util$wfback (&l_snap);
			}
		}

	UTIL$ATOMIC_STORE(&s_wfbusy, 0);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The synchronous output of one record: end a torn line first, write the record whole, count it when it fails,
**	and after a record which went out write the summary of the failures before it.
**
**  FORMAL PARAMETERS:
**
**	a_fd	- the log descriptor
**	a_buf	- the record
**	a_len	- its length, octets
**--
*/
static	void	s_util$logwrite (
		int		a_fd,
	const void		*a_buf,
		size_t		a_len
		)
{
int	l_nl = UTIL$ATOMIC_LOAD(&s_wftorn) && UTIL$ATOMIC_CAS(&s_wftorn, 1, 0);

	if ( s_util$wrall (a_fd, a_buf, a_len, l_nl) && UTIL$ATOMIC_LOAD(&s_wfpend) )
		s_util$wflush (a_fd);
}



/*
 * The event of a record: what s_util$logbegin() took at the call, for s_util$logsink().
 */
typedef struct util_logev_t {
	struct timespec	ts;			/* The event time: CLOCK_REALTIME at the call (ring)		*/
	unsigned	tid;			/* The caller's thread id					*/
	unsigned	cond;			/* The condition value ($PUTMSG*), 0 for $LOG*, $TRACE ...	*/
	unsigned	sev;			/* STS$K_* of the record					*/
	const char	*fac;			/* The facility name of a $LOG* record, NULL otherwise		*/
	int		pfxlen;			/* Octets at the start of the record kept for the prefix	*/
	int		ring;			/* 1 - the prefix is not rendered, the record goes to the ring	*/
} UTIL$LOGEV;

#ifndef	_WIN32

#include	<poll.h>
#include	<signal.h>
#include	<sys/socket.h>

/*
 * The log ring of TheWorks 50-3, stage 1.  The body of a record is formatted at the call into the ring; the prefix (time
 * text, thread id) is rendered at the output from the event time kept in the record.  The ring is a byte ring of records,
 * each a header and the body, contiguous, 8-aligned; a record which does not fit at the end leaves a PAD marker and goes
 * to the start.  <lock> guards the positions, the sequence, the loss accounting and the counters of the input side;
 * <olock> serialises the output: the staging buffer, the descriptor, one write-out at a time.  Lock order: <olock>, then
 * <lock>.  <olock> is held only while writing out what can go without blocking - never across a wait (s_ring$wait()
 * polls without it), so a drain, a fork() or __util$setlogfd() is never held up by a waiting ERROR record.
 *
 * Any thread may log: records of all threads go into the ring under <lock> (the order of the ring is the order of the
 * sequence numbers).  The output is done by whoever calls __util$logdrain()/__util$logflush() - normally the loop thread
 * of the daemon - and by an ERROR/FATAL record which waits for room.
 */
enum	{
	UTIL$K_LR_REC = 1,			/* A record with a prefix					*/
	UTIL$K_LR_RAW,				/* A line without a prefix: __util$out(), the lines of $DUMPHEX	*/
	UTIL$K_LR_PAD				/* The rest of the ring up to its end is unused			*/
};

typedef struct util_logrec_t {
	uint32_t	len;			/* The footprint in the ring, header included, a multiple of 8	*/
	uint16_t	kind;			/* UTIL$K_LR_*							*/
	uint16_t	bodylen;		/* Octets of the body (with its <LF>)				*/
	uint32_t	tid;			/* The thread id						*/
	uint32_t	cond;			/* The condition value, 0 - none				*/
	uint64_t	seq;			/* The sequence number						*/
	int64_t		ns;			/* The event time, ns since the Epoch (CLOCK_REALTIME)		*/
} UTIL$LOGREC;

/*
 * The sizes and the defaults.  The body of a loss record: the head (about 240 octets with every number at its longest)
 * and UTIL$K_LOSSTOP names of at most UTIL$K_LOSSNAME - 1 octets with a count each, and "others <n>": under 1100 octets,
 * so it is never cut and its counts always add up.
 */
#define	UTIL$K_LR_HDR		((uint64_t) sizeof(UTIL$LOGREC))			/* 32 */
#define	UTIL$K_LR_FOOT(blen)	((UTIL$K_LR_HDR + (uint64_t) (blen) + 7) & ~(uint64_t) 7)
#define	UTIL$K_LOSSNAME		64							/* A name in a loss record, NUL included	*/
#define	UTIL$K_LOSSBODY		1280							/* The body of a loss record, at most	*/
#define	UTIL$K_LR_RFOOT(blen)	UTIL$K_LR_FOOT(UTIL$K_PFXMAX + (blen))		/* A record and its prefix, at most	*/
#define	UTIL$K_LOSSFOOT		UTIL$K_LR_RFOOT(UTIL$K_LOSSBODY)
#define	UTIL$K_RESERVE		(2 * UTIL$K_LOSSFOOT)		/* Kept free by the ordinary records: a loss record and a PAD	*/
#define	UTIL$K_LOSSKEYS		16							/* Message codes counted one by one	*/
#define	UTIL$K_LOSSTOP		8							/* ... of them, named in the record	*/
#define	UTIL$K_STGSZ		(64 * 1024)						/* The staging buffer of the output	*/
#define	UTIL$K_STGREC		2048							/* Records in it, at most		*/
#define	UTIL$K_RINGMIN		(64 * 1024)
#define	UTIL$K_RINGMAX		((uint64_t) 1 << 31)
#define	UTIL$K_RINGDEF		(1024 * 1024)						/* Default ring size (owner's decision 8)	*/
#define	UTIL$K_EXITMS		2000							/* Default exit flush limit, ms		*/
#define	UTIL$K_WAITMS		1000							/* Default ERROR/FATAL wait, ms		*/
#define	UTIL$K_POLLMS		100							/* The longest single poll() of a wait	*/
#define	UTIL$K_SOCKPIECE	512							/* Darwin: the longest send() to a blocking
												** stream socket without SO_SNDLOWAT	*/
#define	UTIL$K_NOBUFSMAX	200							/* ENOBUFS of one datagram: tries (1 ms
												** apart), then it is dropped		*/

enum	{
	UTIL$K_FD_UNKNOWN = 0,			/* Not checked yet						*/
	UTIL$K_FD_PLAIN,			/* A regular file or a block device: write() of all of it	*/
	UTIL$K_FD_SOCK,				/* A stream socket: send(MSG_DONTWAIT)				*/
	UTIL$K_FD_DGRAM,			/* A datagram or seqpacket socket (syslog, journald): one record per send()	*/
	UTIL$K_FD_PIPE				/* A pipe, FIFO, terminal or other device: <= PIPE_BUF cut at a record end	*/
};

enum	{
	UTIL$K_OUT_EMPTY = 0,			/* Everything is out						*/
	UTIL$K_OUT_BLOCK,			/* The descriptor would block					*/
	UTIL$K_OUT_MORE,			/* Progress: try again						*/
	UTIL$K_OUT_FAIL				/* write() failed, the records are counted and dropped		*/
};

/* One message code (or facility and severity of a $LOG record) of the records not accepted */
typedef struct util_losskey_t {
	uint64_t	count;
	uint32_t	cond;			/* The condition value, 0 - a $LOG* record: <fac> and <sev>	*/
	uint32_t	sev;
	char		fac [64];		/* The facility name, its first 63 octets (longer ones with the same start merge)	*/
} UTIL$LOSSKEY;

typedef struct util_lossacc_t {
	uint64_t	count;			/* Records not accepted, 0 - no loss pending			*/
	uint64_t	octets;			/* Their body octets						*/
	uint64_t	seq1, seq2;		/* The first and the last sequence number			*/
	int64_t		ns1, ns2;		/* The first and the last event time				*/
	uint64_t	others;			/* Records of codes which found no slot in keys[]		*/
	unsigned	nkeys;
	UTIL$LOSSKEY	keys [UTIL$K_LOSSKEYS];
} UTIL$LOSSACC;

static struct util_logring_t {
	pthread_mutex_t	lock;			/* The input side (see above)					*/
	long		active;			/* Atomic: 1 - the records go through the ring			*/
	long		atfork;			/* The fork handlers and the exit handler are registered	*/
	long		stuck;			/* Atomic: a wait ran out of time and nothing went out since: no more waits	*/
	unsigned	flags;			/* UTIL$M_LOGRING_*						*/
	unsigned	exitms, waitms;		/* The limits of the exit flush and of an ERROR/FATAL wait	*/

	/* Input side, under <lock> */
	uint8_t		*buf;
	uint64_t	size;			/* Octets of <buf>						*/
	uint64_t	head, tail;		/* Running counts of the octets put and taken			*/
	uint64_t	nrec;			/* Records in the ring						*/
	uint64_t	seq;			/* The next sequence number					*/
	uint64_t	hyst;			/* Free octets a loss record waits for (the hysteresis)		*/
	UTIL$LOSSACC	loss;
	UTIL$LOGSTAT	st;			/* The counters of the input side				*/

	/* Output side: atomic counters, read by __util$logstat() without <olock> */
	uint64_t	o_written, o_wroctets, o_partial, o_eagain;
	uint64_t	o_fail, o_failoct;	/* Records of this ring not written (write() failed, ring ended), their octets	*/
	long		stgpend;		/* Atomic: records in <stg> not written yet			*/

	/* Output side, under <olock> */
	char		*stg;			/* The rendered records, being written				*/
	uint32_t	stglen, stgoff;		/* Octets in it, octets written					*/
	uint32_t	stgn, stgw;		/* Records in it, records written in full			*/
	int		stgnl;			/* 1 - <stg> starts with the "\n" which ends a torn line	*/
	int32_t		stgsumi;		/* The index of the write-failure summary in <stg>, -1 - none	*/
	uint32_t	stgend [UTIL$K_STGREC];	/* The end of each record in <stg>				*/
	uint64_t	stgseq [UTIL$K_STGREC];	/* ... and its sequence number					*/
	int		sumpend;		/* A write-failure summary is in the ring or in <stg>, not out yet	*/
	uint64_t	sumseq;			/* ... its sequence number					*/
	UTIL$WFAIL	sumsnap;		/* ... the snapshot it was built of				*/
	int		wrok;			/* The last write succeeded: a write-failure summary may be built	*/
	int		fd;			/* The descriptor <fdkind> was found for			*/
	int		fdkind;			/* UTIL$K_FD_*							*/
	int		wfd;			/* The descriptor written to: <fd>, or our own non-blocking one	*/
	int		wown;			/* 1 - <wfd> is ours (closed by s_ring$fdreset())		*/
	int		wpoll;			/* 1 - poll() POLLOUT before a write (UTIL$K_FD_PIPE, blocking;
					** UTIL$K_FD_SOCK, blocking, on Darwin)				*/
	int		wlowat;			/* Darwin, UTIL$K_FD_SOCK with <wpoll>: the longest send()	*/
	int		nobufs;			/* ENOBUFS in a row for the datagram now being sent		*/
	dev_t		fdev;			/* What was behind <fd>: a change is found before every write	*/
	ino_t		fino;
	mode_t		fmode;
	int		fnb;			/* <fd> was in non-blocking mode				*/
	int		fswitch;		/* __util$setlogfd()/__util$deflog() gave another descriptor	*/
	UTIL$PFXCACHE	pfxc;			/* The date-time cache of the output				*/
	uint64_t	donesq;			/* 1 + the sequence number of the last record which left <stg> (out, or failed)	*/

	/* The crash dump (TheWorks 50-3, the owner's decision of 07-DEC-2026): read by the signal handler without a lock */
	UTIL$PFXCACHE	ipfxc;			/* The date-time cache of the prefixes rendered at the call (<lock>)	*/
	long		instore;		/* Atomic: a record is being stored (not committed yet)		*/
	uint64_t	rtail;			/* Atomic: the ring position up to which the records are in <stg>	*/
	pthread_mutex_t	olock;			/* The output side						*/
	uintptr_t	owner;			/* Atomic: the key of the thread which holds <olock>, 0 - none (a hint)	*/
	uint64_t	dumped, dumpoctets;	/* Atomic: what the crash dump wrote					*/
	uint64_t	endleft;		/* Records counted as not written when the ring was switched off (<lock>)	*/
} s_ring = { .lock = PTHREAD_MUTEX_INITIALIZER, .olock = PTHREAD_MUTEX_INITIALIZER, .wfd = -1, .stgsumi = -1 };

static	long	s_crashing;			/* Atomic: the crash handler runs - the output stops, the handler writes	*/
static	void	s_crash$handler (int a_sig, siginfo_t *a_si, void *a_uc);

/* <lock> taken and let go */
static inline void	s_ring$lock (void)
{
	pthread_mutex_lock (&s_ring.lock);
}

static inline void	s_ring$unlock (void)
{
	pthread_mutex_unlock (&s_ring.lock);
}

/* With the ring on? (for the clock of stage 0) */
static	long	s_util$ringon (void)
{
	return	UTIL$ATOMIC_LOAD(&s_ring.active);
}

/* Free octets of the ring for a record of <a_foot> octets: with the PAD it may need at the end, 0 - it does not fit */
static inline int	s_ring$fits (
		uint64_t	a_foot
		)
{
uint64_t l_pos = s_ring.head % s_ring.size, l_free = s_ring.size - (s_ring.head - s_ring.tail);
uint64_t l_pad = (l_pos + a_foot > s_ring.size) ? s_ring.size - l_pos : 0;

	return	l_free >= l_pad + a_foot;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Put a record into the ring (under <lock>; s_ring$fits(UTIL$K_LR_RFOOT(blen)) said it fits): the record is stored as
**	the text it will be written as - the prefix is rendered here, with its sequence number - so the crash handler can
**	write it as it is.  The record is committed by the store of <head> (release) after the text; <instore> tells the
**	crash handler that a record was half stored.
**
**  FORMAL PARAMETERS:
**
**	a_kind	- UTIL$K_LR_REC (a prefix is rendered) or UTIL$K_LR_RAW
**	a_tid, a_cond, a_ns - the thread id, the condition value, the event time of the record
**	a_body, a_blen	- the text after the prefix and its length
**
**  COMPLETION STATUS:
**	The sequence number of the record.
**--
*/
static	uint64_t	s_ring$store (
		unsigned	a_kind,
		unsigned	a_tid,
		unsigned	a_cond,
		int64_t		a_ns,
	const char		*a_body,
		unsigned	a_blen
		)
{
uint64_t	l_foot, l_pos = s_ring.head % s_ring.size, l_used, l_head = s_ring.head, l_seq = __atomic_fetch_add (&s_ring.seq, 1, __ATOMIC_RELAXED);
UTIL$LOGREC	*l_rec;
char		l_pfx [UTIL$K_PFXMAX];
int		l_pl = 0;
struct timespec	l_ts;

	if ( UTIL$K_LR_REC == a_kind )
		{
		l_ts.tv_sec = (time_t) (a_ns / 1000000000LL);
		l_ts.tv_nsec = (long) (a_ns % 1000000000LL);
		l_pl = s_util$pfxrender (l_pfx, &l_ts, a_tid, &s_ring.ipfxc, s_ring.flags, l_seq);
		}

	l_foot = UTIL$K_LR_FOOT(l_pl + a_blen);

	__atomic_store_n (&s_ring.instore, 1, __ATOMIC_RELAXED);

	if ( l_pos + l_foot > s_ring.size )		/* No room up to the end: a PAD there, the record at the start	*/
		{
		l_rec = (UTIL$LOGREC *) (s_ring.buf + l_pos);
		l_rec->len = (uint32_t) (s_ring.size - l_pos);
		l_rec->kind = UTIL$K_LR_PAD;
		l_head += s_ring.size - l_pos;
		l_pos = 0;
		}

	l_rec = (UTIL$LOGREC *) (s_ring.buf + l_pos);
	l_rec->len = (uint32_t) l_foot;
	l_rec->kind = (uint16_t) a_kind;
	l_rec->bodylen = (uint16_t) (l_pl + a_blen);
	l_rec->tid = a_tid;
	l_rec->cond = a_cond;
	l_rec->seq = l_seq;
	l_rec->ns = a_ns;
	memcpy (l_rec + 1, l_pfx, (size_t) l_pl);
	memcpy ((char *) (l_rec + 1) + l_pl, a_body, a_blen);

	__atomic_store_n (&s_ring.head, l_head + l_foot, __ATOMIC_RELEASE);	/* Committed	*/

	if ( a_ns > __atomic_load_n (&s_util$lastns, __ATOMIC_RELAXED) )
		__atomic_store_n (&s_util$lastns, a_ns, __ATOMIC_RELAXED);	/* Under <lock>: no other writer	*/
	__atomic_store_n (&s_ring.instore, 0, __ATOMIC_RELEASE);
	s_ring.nrec++;
	s_ring.st.accepted++;

	l_used = s_ring.head - s_ring.tail;
	if ( l_used > s_ring.st.hiwat )
		s_ring.st.hiwat = l_used;

	return	l_seq;
}

/* Count a record which is not accepted (under <lock>): the loss accounting, its own sequence number */
static	void	s_ring$lossadd (
	const UTIL$LOGEV	*a_ev,
		unsigned	a_blen,
		int64_t		a_ns
		)
{
UTIL$LOSSACC	*l_la = &s_ring.loss;
UTIL$LOSSKEY	*l_k;
unsigned	l_i;
uint64_t	l_seq = __atomic_fetch_add (&s_ring.seq, 1, __ATOMIC_RELAXED);
const char	*l_fac = (a_ev->fac && !a_ev->cond) ? a_ev->fac : "";

	if ( !l_la->count )
		{
		l_la->seq1 = l_seq;
		l_la->ns1 = a_ns;
		}

	l_la->seq2 = l_seq;
	l_la->ns2 = a_ns;
	l_la->count++;
	l_la->octets += a_blen;
	s_ring.st.lost++;
	s_ring.st.lostoctets += a_blen;

	for ( l_i = 0; l_i < l_la->nkeys; l_i++ )
		{
		l_k = &l_la->keys[l_i];

		if ( a_ev->cond ? (l_k->cond == a_ev->cond)
			: (!l_k->cond && (l_k->sev == a_ev->sev) && !strncmp(l_k->fac, l_fac, sizeof(l_k->fac) - 1)) )
			{
			l_k->count++;
			return;
			}
		}

	if ( l_la->nkeys >= UTIL$K_LOSSKEYS )
		{
		l_la->others++;
		return;
		}

	l_k = &l_la->keys[l_la->nkeys++];
	l_k->count = 1;
	l_k->cond = a_ev->cond;
	l_k->sev = a_ev->sev;
	strncpy (l_k->fac, l_fac, sizeof(l_k->fac) - 1);
	l_k->fac[sizeof(l_k->fac) - 1] = '\0';
}

/* The name of a loss key into <a_out> (UTIL$K_LOSSNAME octets): FAC-MNEMONIC, %X<code> without a mnemonic, FAC-S of a $LOG record; cut to the field */
static	int	s_ring$keyname (
		char		*a_out,
	const UTIL$LOSSKEY	*a_k
		)
{
EMSG_RECORD *l_mr;
int	l_n;

	if ( !a_k->cond )
		l_n = snprintf (a_out, UTIL$K_LOSSNAME, "%s-%c", a_k->fac[0] ? a_k->fac : "NONAME", s_severity[a_k->sev & 7]);
	else if ( (1 & __util$getmsg (a_k->cond, &l_mr)) && l_mr->mnemonic && *l_mr->mnemonic )
		l_n = snprintf (a_out, UTIL$K_LOSSNAME, "%s-%s", (l_mr->facname && *l_mr->facname) ? l_mr->facname : "NONAME", l_mr->mnemonic);
	else	l_n = snprintf (a_out, UTIL$K_LOSSNAME, "%%X%08X", a_k->cond);

	return	$MIN(l_n, UTIL$K_LOSSNAME - 1);
}

/* Order of the loss keys for the record: the most frequent first */
static	int	s_ring$keycmp (
	const void	*a_k1,
	const void	*a_k2
		)
{
const UTIL$LOSSKEY *l_k1 = a_k1, *l_k2 = a_k2;

	return	(l_k1->count < l_k2->count) ? 1 : (l_k1->count > l_k2->count) ? -1 : 0;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The text of the pending loss record (under <lock>): "%UTILS-W-LOGLOST, <n> records (<o> octets) not accepted,
**	the log ring was full: seq <first>..<last>, <time>..<time>: <FAC-MNEMONIC n>, ..., others <n>" and <LF>.
**	UTIL$K_LOSSBODY is enough for every number at its longest: the text is never cut, the counts add up to <n>.
**
**  FORMAL PARAMETERS:
**
**	a_body	- the output buffer, UTIL$K_LOSSBODY octets
**
**  COMPLETION STATUS:
**	The length of the text, octets.
**--
*/
static	int	s_ring$lossbody (
		char		*a_body
		)
{
UTIL$LOSSACC	*l_la = &s_ring.loss;
static char	l_t1 [UTIL$K_PFXMAX], l_t2 [UTIL$K_PFXMAX], l_name [UTIL$K_LOSSNAME];	/* Under <lock>: one caller at a	*/
static UTIL$LOSSKEY	l_keys [UTIL$K_LOSSKEYS];				/* time, off the stack of the logger	*/
uint64_t	l_others = l_la->others;
int		l_n, l_l1, l_l2, l_ln;
unsigned	l_i;

	l_l1 = s_util$tmtext (l_t1, l_la->ns1);
	l_l2 = s_util$tmtext (l_t2, l_la->ns2);

	l_n = snprintf (a_body, UTIL$K_LOSSBODY, "%%UTILS-W-LOGLOST, %llu record(s) (%llu octets) not accepted, the log ring was full: "
		"seq %llu..%llu, %.*s..%.*s:", (unsigned long long) l_la->count, (unsigned long long) l_la->octets,
		(unsigned long long) l_la->seq1, (unsigned long long) l_la->seq2, l_l1, l_t1, l_l2, l_t2);

	memcpy (l_keys, l_la->keys, l_la->nkeys * sizeof(l_keys[0]));
	qsort (l_keys, l_la->nkeys, sizeof(l_keys[0]), s_ring$keycmp);

	for ( l_i = 0; l_i < l_la->nkeys; l_i++ )
		{
		if ( l_i >= UTIL$K_LOSSTOP )
			{
			l_others += l_keys[l_i].count;
			continue;
			}

		l_ln = s_ring$keyname (l_name, &l_keys[l_i]);
		l_n += snprintf (a_body + l_n, (size_t) (UTIL$K_LOSSBODY - l_n), "%s %.*s %llu", l_i ? "," : "", l_ln, l_name,
			(unsigned long long) l_keys[l_i].count);
		}

	if ( l_others )
		l_n += snprintf (a_body + l_n, (size_t) (UTIL$K_LOSSBODY - l_n), "%s others %llu", l_la->nkeys ? "," : "",
			(unsigned long long) l_others);

	a_body[l_n++] = '\n';				/* Below UTIL$K_LOSSBODY - 1 by the sizes above	*/

	return	l_n;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Put the pending loss record into the ring, at the gap, if there are at least <a_extra> octets free besides it
**	(under <lock>).  The record is built here, by the writer (s_ring$lossbody()).
**
**  FORMAL PARAMETERS:
**
**	a_extra	- free octets to leave besides the loss record (the hysteresis, or the room of the record which follows)
**
**  COMPLETION STATUS:
**	1 - no loss is pending (any more), 0 - the loss record is still pending.
**--
*/
static	int	s_ring$lossput (
		uint64_t	a_extra
		)
{
static char	l_body [UTIL$K_LOSSBODY];				/* Under <lock>: off the stack of the logger */
struct timespec	l_ts;
int		l_n;

	if ( !s_ring.loss.count )
		return	1;

	if ( !s_ring$fits (UTIL$K_LOSSFOOT + a_extra) )
		return	0;

	l_n = s_ring$lossbody (l_body);
	s_ring$store (UTIL$K_LR_REC, s_util$gettid (), UTIL$_LOGLOST, s_util$nowns(&l_ts), l_body, (unsigned) l_n);
	s_ring.st.lossrecs++;

	memset (&s_ring.loss, 0, sizeof(s_ring.loss));

	return	1;
}

/* Forget the kind of the log descriptor (a new one, the ring ends): our own descriptor of it is closed (under <olock>) */
static	void	s_ring$fdreset (void)
{
	if ( s_ring.wown && (0 <= s_ring.wfd) )
		close (s_ring.wfd);

	s_ring.wfd = -1;
	s_ring.wown = 0;
	s_ring.nobufs = 0;
	s_ring.fdkind = UTIL$K_FD_UNKNOWN;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The kind of the log descriptor and how to write to it (under <olock>), checked before every write: what is behind
**	the descriptor (device, inode, type) and its non-blocking mode are compared with what was found the time before, so
**	a dup2() over it, or a close() and an open() of another object into its number, is seen at the next write; a record
**	which went out in part to the old object is written whole to the new one.
**	- A regular file, a block device: write() of all that waits.
**	- A stream socket: send(MSG_DONTWAIT).
**	- A datagram or seqpacket socket (syslog, journald): send(MSG_DONTWAIT) of one record at a time.
**	- A pipe, a FIFO, a terminal, another device: at most PIPE_BUF octets cut at a record end, so a record is not torn
**	  by another writer of the same pipe.  The write never blocks: in non-blocking mode (somebody else set it) - as it
**	  is; on Linux - through a non-blocking descriptor of our own, opened through /proc/self/fd/<n> (a new open file
**	  description: the flag does not reach the shell or the terminal which share the inherited one); elsewhere only
**	  after poll() said POLLOUT - which does not block for a pipe and may still block for a terminal with less room
**	  than the piece.  O_NONBLOCK is never set on the inherited descriptor.
**
**  COMPLETION STATUS:
**	UTIL$K_FD_*.
**--
*/
static	int	s_ring$fdkind (void)
{
struct stat l_st;
int	l_fl, l_ok, l_nb, l_type = 0;
socklen_t l_tl = sizeof(l_type);
uint32_t l_start;

	l_ok = !fstat (g_logoutput, &l_st);
	l_fl = fcntl (g_logoutput, F_GETFL);
	l_nb = (0 <= l_fl) && (l_fl & O_NONBLOCK);

	if ( (s_ring.fdkind != UTIL$K_FD_UNKNOWN) && (s_ring.fd == g_logoutput) && l_ok && (l_st.st_dev == s_ring.fdev)
		&& (l_st.st_ino == s_ring.fino) && ((l_st.st_mode & S_IFMT) == s_ring.fmode) && (l_nb == s_ring.fnb) )
		return	s_ring.fdkind;

	/* Another object: a record which went out in part to the old one goes whole to the new one (the old one keeps a torn
	** line, there is nothing to end it with there); a "\n" for the old torn line is not wanted by the new one
	*/
	if ( ((s_ring.fdkind != UTIL$K_FD_UNKNOWN) && ((s_ring.fd != g_logoutput) || !l_ok || (l_st.st_dev != s_ring.fdev)
		|| (l_st.st_ino != s_ring.fino) || ((l_st.st_mode & S_IFMT) != s_ring.fmode))) || s_ring.fswitch )
		{
		/* Only another object: a change of O_NONBLOCK alone is the same stream, a record started there goes on there	*/
		l_start = s_ring.stgw ? s_ring.stgend[s_ring.stgw - 1] : 0;

		if ( !s_ring.stgw && s_ring.stgnl )
			{
			s_ring.stgoff = $MAX(s_ring.stgoff, 1);
			l_start = 1;
			}

		if ( (s_ring.stgw < s_ring.stgn) && (s_ring.stgoff > l_start) )
			s_ring.stgoff = l_start;
		}

	s_ring.fswitch = 0;
	s_ring$fdreset ();
	s_ring.fd = s_ring.wfd = g_logoutput;
	s_ring.wpoll = 0;
	s_ring.fnb = l_nb;

	if ( !l_ok )					/* A bad descriptor: write() says what it is, the next write looks again	*/
		{
		s_ring.fmode = 0;
		return	s_ring.fdkind = UTIL$K_FD_PLAIN;
		}

	s_ring.fdev = l_st.st_dev;
	s_ring.fino = l_st.st_ino;
	s_ring.fmode = l_st.st_mode & S_IFMT;

	if ( S_ISREG(l_st.st_mode) || S_ISBLK(l_st.st_mode) )
		return	s_ring.fdkind = UTIL$K_FD_PLAIN;

	if ( S_ISSOCK(l_st.st_mode) )
		{
		s_ring.fdkind = (!getsockopt (s_ring.fd, SOL_SOCKET, SO_TYPE, &l_type, &l_tl) && ((SOCK_DGRAM == l_type) || (SOCK_SEQPACKET == l_type)))
			? UTIL$K_FD_DGRAM : UTIL$K_FD_SOCK;
#ifdef	__APPLE__
		/* Darwin: send(MSG_DONTWAIT) to a blocking AF_UNIX stream socket still waits for room for all of it.  poll()
		** says POLLOUT when there is room for SO_SNDLOWAT octets: a piece no longer than that does not block - unless
		** another writer of the same socket takes the room between the poll() and the send()
		*/
		if ( (UTIL$K_FD_SOCK == s_ring.fdkind) && !l_nb )
			{
			l_tl = sizeof(s_ring.wlowat);

			if ( getsockopt (s_ring.fd, SOL_SOCKET, SO_SNDLOWAT, &s_ring.wlowat, &l_tl) || (0 >= s_ring.wlowat) )
				s_ring.wlowat = UTIL$K_SOCKPIECE;

			s_ring.wpoll = 1;
			}
#endif
		return	s_ring.fdkind;
		}

	s_ring.fdkind = UTIL$K_FD_PIPE;

	/* Already non-blocking; or not open for writing (the read end of a pipe): not opened again - the write gives its own
	** error, counted as any other
	*/
	if ( l_nb || (0 > l_fl) || ((O_WRONLY != (l_fl & O_ACCMODE)) && (O_RDWR != (l_fl & O_ACCMODE))) )
		return	s_ring.fdkind;

#ifdef	__linux__
	{
	char	l_path [32];
	int	l_wfd;

	snprintf (l_path, sizeof(l_path), "/proc/self/fd/%d", s_ring.fd);

	if ( 0 <= (l_wfd = open (l_path, O_WRONLY | O_NONBLOCK | O_NOCTTY | O_CLOEXEC)) )
		{
		s_ring.wfd = l_wfd;
		s_ring.wown = 1;

		return	s_ring.fdkind;
		}
	}
#endif

	s_ring.wpoll = 1;

	return	s_ring.fdkind;
}

/* The summary in <stg> did not go out: its counts go back (the record itself is counted as not written by the caller) */
static	void	s_ring$sumback (void)
{
	if ( !s_ring.sumpend )
		return;

	s_util$wfback (&s_ring.sumsnap);
	s_ring.sumpend = 0;
	s_ring.stgsumi = -1;
	UTIL$ATOMIC_STORE(&s_wfbusy, 0);
}

/* A write of the staging buffer failed (not EAGAIN/EINTR): its records not written are counted and dropped (under <olock>) */
static	void	s_ring$stgfail (
		int		a_err
		)
{
uint32_t	l_first = s_ring.stgw, l_start = l_first ? s_ring.stgend[l_first - 1] : 0;

	/* The "\n" which was to end a torn line did not go out: the line is still torn	*/
	if ( s_ring.stgnl && !s_ring.stgoff )
		UTIL$ATOMIC_STORE(&s_wftorn, 1);

	if ( s_ring.stgnl && !l_first )
		l_start = 1;

	if ( (s_ring.stgsumi >= 0) && ((uint32_t) s_ring.stgsumi >= l_first) )
		s_ring$sumback ();

	if ( s_ring.stgn > l_first )
		{
		s_util$wfadd (s_ring.stgn - l_first, s_ring.stglen - $MAX(s_ring.stgoff, l_start), a_err, s_ring.stgoff > l_start,
			s_ring.stgseq[l_first], s_ring.stgseq[s_ring.stgn - 1], 1);
		__atomic_add_fetch (&s_ring.o_fail, s_ring.stgn - l_first, __ATOMIC_RELAXED);
		__atomic_add_fetch (&s_ring.o_failoct, s_ring.stglen - $MAX(s_ring.stgoff, l_start), __ATOMIC_RELAXED);
		}

	if ( s_ring.stgn )
		s_ring.donesq = s_ring.stgseq[s_ring.stgn - 1] + 1;
	s_ring.stgoff = s_ring.stglen;
	s_ring.stgw = s_ring.stgn;
	s_ring.wrok = 0;
	__atomic_store_n (&s_ring.stgpend, 0, __ATOMIC_RELAXED);
}

/*
 * A datagram socket refused one record (EMSGSIZE, ECONNREFUSED ...; Darwin: ENOBUFS UTIL$K_NOBUFSMAX times): that record is counted as not written and the
 * next one is tried - a datagram is all or nothing, the records after it are not touched.  (Under <olock>.)
 */
static	void	s_ring$dgfail (
		int		a_err
		)
{
uint32_t	l_i = s_ring.stgw, l_start = l_i ? s_ring.stgend[l_i - 1] : 0;

	if ( (s_ring.stgsumi >= 0) && ((uint32_t) s_ring.stgsumi == l_i) )
		s_ring$sumback ();

	s_util$wfadd (1, s_ring.stgend[l_i] - $MAX(s_ring.stgoff, l_start), a_err, 0, s_ring.stgseq[l_i], s_ring.stgseq[l_i], 1);
	__atomic_add_fetch (&s_ring.o_fail, 1, __ATOMIC_RELAXED);
	__atomic_add_fetch (&s_ring.o_failoct, s_ring.stgend[l_i] - $MAX(s_ring.stgoff, l_start), __ATOMIC_RELAXED);

	s_ring.donesq = s_ring.stgseq[l_i] + 1;
	s_ring.stgoff = s_ring.stgend[l_i];
	s_ring.stgw++;
	__atomic_store_n (&s_ring.stgpend, (long) (s_ring.stgn - s_ring.stgw), __ATOMIC_RELAXED);
}

/* How many octets from <stgoff> to write to a pipe or a terminal: whole records up to PIPE_BUF, or PIPE_BUF of a longer one */
static	size_t	s_ring$piece (void)
{
size_t		l_len = 0, l_lim = s_ring.stgoff + PIPE_BUF;
uint32_t	l_i;

	for ( l_i = s_ring.stgw; (l_i < s_ring.stgn) && (s_ring.stgend[l_i] <= l_lim); l_i++ )
		l_len = s_ring.stgend[l_i] - s_ring.stgoff;

	if ( !l_len )					/* The record in hand is longer than PIPE_BUF	*/
		l_len = $MIN((size_t) (s_ring.stglen - s_ring.stgoff), (size_t) PIPE_BUF);

	return	l_len;
}

/* Darwin, a blocking stream socket: poll() says there is room (or an error, which the send() then gives) */
static	int	s_ring$sockready (void)
{
struct pollfd	l_pfd;

	l_pfd.fd = s_ring.fd;
	l_pfd.events = POLLOUT;
	l_pfd.revents = 0;

	return	(0 < poll (&l_pfd, 1, 0)) && (l_pfd.revents & (POLLOUT | POLLERR | POLLHUP | POLLNVAL));
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	One write of the staging buffer, the way s_ring$fdkind() says, without blocking.  A partial write is remembered.
**	(Under <olock>.)
**
**  COMPLETION STATUS:
**	UTIL$K_OUT_BLOCK - the descriptor would block; UTIL$K_OUT_MORE - progress made; UTIL$K_OUT_FAIL - write() failed,
**	the records of the buffer are counted (s_ring$stgfail) and dropped.
**--
*/
static	int	s_ring$write (void)
{
const char	*l_p;
size_t		l_len, l_want = 0;
ssize_t		l_n;
struct pollfd	l_pfd;
int		l_kind;

	if ( UTIL$ATOMIC_LOAD(&s_crashing) )		/* The crash handler writes now	*/
		return	UTIL$K_OUT_BLOCK;

	l_kind = s_ring$fdkind ();			/* First: a new object behind the descriptor moves <stgoff> back	*/
	l_p = s_ring.stg + s_ring.stgoff;
	l_len = s_ring.stglen - s_ring.stgoff;

	switch ( l_kind )
		{
		case UTIL$K_FD_SOCK:
			if ( s_ring.wpoll )			/* Darwin, a blocking socket: see s_ring$fdkind()	*/
				{
				if ( !s_ring$sockready () )
					{
					__atomic_add_fetch (&s_ring.o_eagain, 1, __ATOMIC_RELAXED);
					return	UTIL$K_OUT_BLOCK;
					}

				l_want = l_len;			/* A cut here is a partial write too	*/
				l_len = $MIN(l_len, (size_t) s_ring.wlowat);
				}

			l_n = send (s_ring.wfd, l_p, l_len, MSG_DONTWAIT);
			break;

		case UTIL$K_FD_DGRAM:
			if ( !s_ring.stgw && s_ring.stgnl && !s_ring.stgoff )
				s_ring.stgoff = 1;			/* No torn line in a datagram: the "\n" is not sent	*/

			l_p = s_ring.stg + s_ring.stgoff;
			l_len = s_ring.stgend[s_ring.stgw] - s_ring.stgoff;
			l_n = send (s_ring.wfd, l_p, l_len, MSG_DONTWAIT);
			break;

		case UTIL$K_FD_PIPE:
			if ( s_ring.wpoll )
				{
				l_pfd.fd = s_ring.fd;
				l_pfd.events = POLLOUT;
				l_pfd.revents = 0;

				if ( 0 >= poll (&l_pfd, 1, 0) )
					{
					__atomic_add_fetch (&s_ring.o_eagain, 1, __ATOMIC_RELAXED);
					return	UTIL$K_OUT_BLOCK;
					}
				}

			l_len = s_ring$piece ();
			l_n = write (s_ring.wfd, l_p, l_len);
			break;

		default:
			l_n = write (s_ring.wfd, l_p, l_len);
		}

	if ( 0 > l_n )
		{
		if ( EINTR == errno )
			return	UTIL$K_OUT_MORE;

		/* Darwin: ENOBUFS of a datagram (a full AF_UNIX receiver, poll() does not wait for it): tried again 1 ms later,
		** UTIL$K_NOBUFSMAX times at most - then the record is dropped as refused (a receiver too small for it)
		*/
#ifdef	__APPLE__
		if ( (UTIL$K_FD_DGRAM == l_kind) && (ENOBUFS == errno) && (++s_ring.nobufs <= UTIL$K_NOBUFSMAX) )
			{
			poll (NULL, 0, 1);
			__atomic_add_fetch (&s_ring.o_eagain, 1, __ATOMIC_RELAXED);
			return	UTIL$K_OUT_BLOCK;
			}
#endif

		if ( (EAGAIN == errno) || (EWOULDBLOCK == errno) )
			{
			__atomic_add_fetch (&s_ring.o_eagain, 1, __ATOMIC_RELAXED);
			return	UTIL$K_OUT_BLOCK;
			}

		if ( UTIL$K_FD_DGRAM == l_kind )
			{
			s_ring.nobufs = 0;
			s_ring$dgfail (errno);			/* A datagram: only this record is lost	*/
			return	UTIL$K_OUT_MORE;
			}

		s_ring$stgfail (errno);
		return	UTIL$K_OUT_FAIL;
		}

	if ( !l_n )
		{
		__atomic_add_fetch (&s_ring.o_eagain, 1, __ATOMIC_RELAXED);
		return	UTIL$K_OUT_BLOCK;
		}

	s_ring.stgoff += (uint32_t) l_n;
	s_ring.wrok = 1;
	s_ring.nobufs = 0;
	__atomic_add_fetch (&s_ring.o_wroctets, (uint64_t) l_n, __ATOMIC_RELAXED);

	if ( (size_t) l_n < $MAX(l_len, l_want) )		/* Less than asked: the rest goes with the next write	*/
		__atomic_add_fetch (&s_ring.o_partial, 1, __ATOMIC_RELAXED);

	while ( (s_ring.stgw < s_ring.stgn) && (s_ring.stgend[s_ring.stgw] <= s_ring.stgoff) )
		{
		if ( (int32_t) s_ring.stgw == s_ring.stgsumi )	/* The write-failure summary is out	*/
			{
			s_util$wfdone ();
			s_ring.sumpend = 0;
			s_ring.stgsumi = -1;
			UTIL$ATOMIC_STORE(&s_wfbusy, 0);
			}

		__atomic_add_fetch (&s_ring.o_written, 1, __ATOMIC_RELAXED);
		s_ring.donesq = s_ring.stgseq[s_ring.stgw] + 1;
		s_ring.stgw++;
		__atomic_store_n (&s_ring.stgpend, (long) (s_ring.stgn - s_ring.stgw), __ATOMIC_RELAXED);
		}

	/* The consumer moves: an ERROR/FATAL may wait for it again */
	if ( UTIL$ATOMIC_LOAD(&s_ring.stuck) )
		UTIL$ATOMIC_STORE(&s_ring.stuck, 0);

	return	UTIL$K_OUT_MORE;
}

/*
 * The write-failure summary goes into the ring as an ordinary record, under <lock>: its sequence number is in the order of
 * the ring.  Only after a write which succeeded (a summary into a descriptor which fails would fail too), one at a time
 * (s_wfbusy is held until it is out or given back).  (Under <olock>.)
 */
static	void	s_ring$sumput (void)
{
char		l_body [UTIL$K_WFBODY];
struct timespec	l_ts;
int		l_n;

	if ( !s_ring.wrok || s_ring.sumpend || !UTIL$ATOMIC_LOAD(&s_wfpend) || !UTIL$ATOMIC_CAS(&s_wfbusy, 0, 1) )
		return;

	s_util$wftake (&s_ring.sumsnap);

	if ( !s_ring.sumsnap.recs )
		{
		UTIL$ATOMIC_STORE(&s_wfbusy, 0);
		return;
		}

	l_n = s_util$wfbody (l_body, &s_ring.sumsnap);

	s_ring$lock ();

	if ( s_ring$fits (UTIL$K_LR_RFOOT(l_n)) )
		{
		s_ring.sumseq = s_ring$store (UTIL$K_LR_REC, s_util$gettid (), UTIL$_LOGWRERR, s_util$nowns (&l_ts), l_body, (unsigned) l_n);
		s_ring.sumpend = 1;
		s_ring$unlock ();

		return;
		}

	s_ring$unlock ();

	s_util$wfback (&s_ring.sumsnap);
	UTIL$ATOMIC_STORE(&s_wfbusy, 0);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Fill the empty staging buffer: the "\n" which ends a torn line, if any; the pending loss record, when there is room
**	for it and <a_hyst> octets more; then the records of the ring up to <a_limit>, as many as fit.  The records are copied
**	outside <lock>: the producers write only into the free part.  (Under <olock>.)
**
**  FORMAL PARAMETERS:
**
**	a_hyst	- free octets the loss record waits for besides itself
**	a_nosum	- 1: no write-failure summary now (a write has just failed - it would fail again at once)
**	a_limit	- the ring position (a value of <head>) not to go past: what s_ring$out() saw at its start
**
**  COMPLETION STATUS:
**	The number of records put into the staging buffer.
**--
*/
static	unsigned	s_ring$fill (
		uint64_t	a_hyst,
		int		a_nosum,
		uint64_t	a_limit
		)
{
uint64_t	l_tail, l_head, l_n = 0;
UTIL$LOGREC	*l_rec;
uint8_t		*l_buf;
uint64_t	l_size;

	s_ring.stglen = s_ring.stgoff = s_ring.stgn = s_ring.stgw = 0;
	s_ring.stgnl = 0;
	s_ring.stgsumi = -1;

	if ( !a_nosum )
		s_ring$sumput ();

	s_ring$lock ();
	s_ring$lossput (a_hyst);
	l_tail = s_ring.tail;
	l_head = $MIN(s_ring.head, a_limit);
	__atomic_store_n (&s_ring.rtail, l_tail, __ATOMIC_RELEASE);
	s_ring$unlock ();

	if ( (l_tail < l_head) && UTIL$ATOMIC_CAS(&s_wftorn, 1, 0) )
		{
		s_ring.stg[s_ring.stglen++] = '\n';		/* It goes out with the first record	*/
		s_ring.stgnl = 1;
		}

	l_buf = s_ring.buf;
	l_size = s_ring.size;

	while ( l_tail < l_head )
		{
		l_rec = (UTIL$LOGREC *) (l_buf + (l_tail % l_size));

		if ( UTIL$K_LR_PAD == l_rec->kind )
			{
			l_tail += l_rec->len;
			continue;
			}

		if ( (s_ring.stgn >= UTIL$K_STGREC) || (s_ring.stglen + l_rec->bodylen > UTIL$K_STGSZ) )
			break;

		if ( s_ring.sumpend && (s_ring.sumseq == l_rec->seq) )
			s_ring.stgsumi = (int32_t) s_ring.stgn;

		memcpy (s_ring.stg + s_ring.stglen, l_rec + 1, l_rec->bodylen);
		s_ring.stglen += l_rec->bodylen;
		s_ring.stgend[s_ring.stgn] = s_ring.stglen;
		s_ring.stgseq[s_ring.stgn] = l_rec->seq;
		s_ring.stgn++;

		l_tail += l_rec->len;
		l_n++;
		__atomic_store_n (&s_ring.rtail, l_tail, __ATOMIC_RELEASE);	/* For the crash dump: in <stg> up to here	*/
		}

	if ( !s_ring.stgn && s_ring.stgnl )			/* Only PADs: the "\n" waits for a record	*/
		{
		s_ring.stglen = 0;
		s_ring.stgnl = 0;
		UTIL$ATOMIC_STORE(&s_wftorn, 1);
		}

	/* The records leave the ring and arrive in <stg> in one step: __util$logfd() never sees them in neither	*/
	s_ring$lock ();
	s_ring.tail = l_tail;
	if ( l_n > s_ring.nrec )				/* Never below 0: counted, not wrapped	*/
		{
		s_ring.st.internal++;
		l_n = s_ring.nrec;
		}
	s_ring.nrec -= l_n;
	__atomic_store_n (&s_ring.stgpend, (long) s_ring.stgn, __ATOMIC_RELAXED);
	s_ring$unlock ();

	return	s_ring.stgn;
}

/*
 * <olock>: a mutex.  Next to it the key of the thread which holds it (<owner>, sequentially consistent): the crash handler
 * reads it to know whether a thread is writing the ring out (it waits for it, at most 200 ms), s_ring$mine() to know that
 * the caller's own output is under it (a handler of the program which logs there writes synchronously).  A siglongjmp()
 * out of the library is not supported: the mutex would stay held.  Nor is exit() from a signal handler which interrupted
 * a log call (exit() is not async-signal-safe; its exit handler takes these locks): leave such a handler by _exit(), and
 * call __util$logcrash() before it for a fatal signal.
 */
static	void	s_ring$olock (void)
{
	pthread_mutex_lock (&s_ring.olock);
	__atomic_store_n (&s_ring.owner, s_util$tkey (), __ATOMIC_SEQ_CST);
}

static	int	s_ring$otrylock (void)
{
	if ( pthread_mutex_trylock (&s_ring.olock) )
		return	0;

	__atomic_store_n (&s_ring.owner, s_util$tkey (), __ATOMIC_SEQ_CST);

	return	1;
}

static	void	s_ring$ounlock (void)
{
	__atomic_store_n (&s_ring.owner, 0, __ATOMIC_SEQ_CST);
	pthread_mutex_unlock (&s_ring.olock);
}

static inline int	s_ring$mine (void)
{
	return	__atomic_load_n (&s_ring.owner, __ATOMIC_SEQ_CST) == s_util$tkey ();
}

/* After a crash dump the ring is closed for good: the records are written synchronously, the output does nothing */
static inline int	s_ring$closed (void)
{
long	l_st = __atomic_load_n (&s_crashing, __ATOMIC_SEQ_CST);

	return	(1 == l_st) || (2 == l_st);		/* UTIL$K_CR_DUMP, UTIL$K_CR_CLOSED - not ENDING	*/
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Write out what can go out without blocking, up to the end of the ring as it is at the start of the call: a writer
**	which keeps logging does not keep it here.  The rest of the staging buffer first, then the ring, a staging buffer at a
**	time.  During or after a crash dump (the ring is closed): nothing.  (Under <olock>.)
**
**  FORMAL PARAMETERS:
**
**	a_hyst	- free octets a pending loss record waits for besides itself
**
**  COMPLETION STATUS:
**	UTIL$K_OUT_EMPTY - all out up to the end seen at the start; UTIL$K_OUT_BLOCK - the descriptor would block.
**--
*/
static	int	s_ring$out (
		uint64_t	a_hyst
		)
{
int		l_rc, l_nosum = 0;
uint64_t	l_limit;

	if ( s_ring$closed () )
		return	UTIL$K_OUT_BLOCK;			/* A dump writes, or wrote: the ring is closed	*/

	s_ring$lock ();
	l_limit = s_ring.head;
	s_ring$unlock ();

	for ( ;; )
		{
		if ( s_ring.stgoff < s_ring.stglen )
			{
			if ( UTIL$K_OUT_BLOCK == (l_rc = s_ring$write ()) )
				return	UTIL$K_OUT_BLOCK;

			l_nosum |= (UTIL$K_OUT_FAIL == l_rc);
			continue;
			}

		if ( !s_ring$fill (a_hyst, l_nosum, l_limit) )
			return	UTIL$K_OUT_EMPTY;
		}
}

/* Milliseconds left until <a_end> (CLOCK_MONOTONIC ns), 0 - none */
static	int	s_ring$msleft (
		int64_t		a_end
		)
{
struct timespec l_ts;
int64_t	l_now;

	clock_gettime (CLOCK_MONOTONIC, &l_ts);
	l_now = (int64_t) l_ts.tv_sec * 1000000000LL + l_ts.tv_nsec;

	return	(l_now >= a_end) ? 0 : (int) ((a_end - l_now + 999999) / 1000000);
}

static	int64_t	s_ring$deadline (
		unsigned	a_ms
		)
{
struct timespec l_ts;

	clock_gettime (CLOCK_MONOTONIC, &l_ts);

	return	(int64_t) l_ts.tv_sec * 1000000000LL + l_ts.tv_nsec + (int64_t) a_ms * 1000000LL;
}

/* Wait for the descriptor (UTIL$K_OUT_BLOCK) or a moment, at most <a_ms>; without any lock */
static	void	s_ring$pause (
		int		a_rc,
		int		a_ms
		)
{
struct pollfd	l_pfd;

	l_pfd.fd = g_logoutput;
	l_pfd.events = POLLOUT;
	l_pfd.revents = 0;
	poll ((UTIL$K_OUT_BLOCK == a_rc) ? &l_pfd : NULL, (UTIL$K_OUT_BLOCK == a_rc) ? 1 : 0, $MIN(a_ms, (UTIL$K_OUT_BLOCK == a_rc) ? UTIL$K_POLLMS : 2));
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Write out everything logged before the call (the sequence numbers below the one it sees at its start), the loss record
**	and the write-failure summary included, waiting for the descriptor up to a time limit.  <olock> is taken for each
**	write-out only, not across the wait.  While the crash handler runs: nothing, at once.
**
**  FORMAL PARAMETERS:
**
**	a_ms	- the time limit, ms
**
**  COMPLETION STATUS:
**	1 - done; 2 - done, but records were counted as not written meanwhile (ringfail); 0 - the time ran out.
**--
*/
static	int	s_ring$wait (
		unsigned	a_ms
		)
{
int64_t		l_end = s_ring$deadline (a_ms);
int		l_done = 0, l_rc, l_ms;
uint64_t	l_target, l_fail0 = __atomic_load_n (&s_ring.o_fail, __ATOMIC_RELAXED);

	s_ring$lock ();
	l_target = s_ring.seq;
	s_ring$unlock ();

	for ( ;; )
		{
		if ( s_ring$closed () || s_ring$mine () )
			return	0;				/* A dump, or our own output under us (a handler of the program)	*/

		s_ring$olock ();

		if ( !UTIL$ATOMIC_LOAD(&s_ring.active) )
			{
			/* Switched off meanwhile (the exit handler, __util$logring_end): done only if nothing was left over	*/
			l_done = !s_ring.endleft;
			s_ring$ounlock ();

			return	(l_done && (__atomic_load_n (&s_ring.o_fail, __ATOMIC_RELAXED) != l_fail0)) ? 2 : l_done;
			}

		l_rc = s_ring$out (0);
		l_done = (s_ring.donesq >= l_target) && !s_ring.sumpend && !(s_ring.wrok && UTIL$ATOMIC_LOAD(&s_wfpend));

		s_ring$lock ();
		if ( s_ring.loss.count && (s_ring.loss.seq1 < l_target) )
			l_done = 0;				/* Lost before the call: its record is not out yet	*/
		if ( !s_ring.nrec && !s_ring.loss.count && (s_ring.stgoff >= s_ring.stglen) && !s_ring.sumpend )
			l_done = l_done || !(s_ring.wrok && UTIL$ATOMIC_LOAD(&s_wfpend));	/* All out (also lost ones ...)	*/
		s_ring$unlock ();

		s_ring$ounlock ();

		if ( l_done )
			break;

		if ( !(l_ms = s_ring$msleft (l_end)) )
			break;

		s_ring$pause (l_rc, l_ms);
		}

	/* Done, but some of it was counted as not written (a failed write, left over): not a clean success	*/
	if ( l_done && (__atomic_load_n (&s_ring.o_fail, __ATOMIC_RELAXED) != l_fail0) )
		l_done = 2;

	return	l_done;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	An ERROR or FATAL record, synchronous (the owner's decision of 07-DEC-2026): the record goes into the ring as any
**	other, then everything up to it is written out, in the order of the sequence numbers, before the call returns - when
**	the error line is in the log, everything before it is too.  Each write-out is bounded by the end of the ring seen at
**	its start, so writers which keep logging do not hold it.  When the ring is full, the record waits for room; the wait
**	is limited by <a_ms> (measured by the clock).  A wait which ran out leaves the reader "stuck": the next ERROR/FATAL
**	records do not wait until the reader takes something.
**
**  FORMAL PARAMETERS:
**
**	a_ev	- the event of the record
**	a_body	- the text after the prefix
**	a_blen	- its length, octets
**	a_ms	- the time limit, ms (waitms; exitms for FATAL)
**
**  COMPLETION STATUS:
**	1 - done (out, or accepted and waiting in the ring when the time ran out, or counted as lost); 0 - the ring is off
**	(the caller writes the record synchronously).
**--
*/
static	int	s_ring$syncerr (
	const UTIL$LOGEV	*a_ev,
	const char		*a_body,
		unsigned	a_blen,
		unsigned	a_ms
		)
{
int64_t		l_end = s_ring$deadline (a_ms), l_ns = (int64_t) a_ev->ts.tv_sec * 1000000000LL + a_ev->ts.tv_nsec;
uint64_t	l_foot = UTIL$K_LR_RFOOT(a_blen), l_seq;
int		l_rc = UTIL$K_OUT_EMPTY, l_ms, l_waited = 0, l_done;

	/* Into the ring, after a pending loss record; a full ring is written out until there is room	*/
	for ( ;; )
		{
		if ( s_ring$closed () )
			return	0;				/* A crash dump closed the ring: the caller writes it synchronously	*/

		s_ring$lock ();

		if ( !UTIL$ATOMIC_LOAD(&s_ring.active) )
			{
			s_ring$unlock ();
			return	0;
			}

		if ( s_ring$lossput (l_foot) && s_ring$fits (l_foot) )
			{
			l_seq = s_ring$store (UTIL$K_LR_REC, a_ev->tid, a_ev->cond, l_ns, a_body, a_blen);
			s_ring$unlock ();
			break;
			}

		if ( !(l_ms = s_ring$msleft (l_end)) )
			{
			s_ring$lossadd (a_ev, a_blen, l_ns);
			s_ring.st.waits++;
			s_ring.st.waitfails++;
			s_ring$unlock ();
			UTIL$ATOMIC_STORE(&s_ring.stuck, 1);

			return	1;
			}

		s_ring$unlock ();

		if ( l_waited )
			s_ring$pause (l_rc, l_ms);

		l_waited = 1;
		s_ring$olock ();
		l_rc = s_ring$out (0);
		s_ring$ounlock ();
		}

	/* Out up to it	*/
	for ( ;; )
		{
		if ( s_ring$closed () )
			return	1;				/* In the ring: the dump wrote it, or counted it	*/

		s_ring$olock ();

		if ( !UTIL$ATOMIC_LOAD(&s_ring.active) )
			{
			s_ring$ounlock ();
			return	1;				/* Switched off: s_ring$leftovers() counted it as not written	*/
			}

		l_rc = s_ring$out (0);
		l_done = s_ring.donesq > l_seq;
		s_ring$ounlock ();

		if ( l_done )
			break;

		if ( !(l_ms = s_ring$msleft (l_end)) )
			{
			UTIL$ATOMIC_STORE(&s_ring.stuck, 1);	/* The record stays in the ring, accepted	*/

			s_ring$lock ();
			s_ring.st.waits++;
			s_ring.st.waitfails++;
			s_ring$unlock ();

			return	1;
			}

		l_waited = 1;
		s_ring$pause (l_rc, l_ms);
		}

	if ( l_waited )
		{
		s_ring$lock ();
		s_ring.st.waits++;
		s_ring$unlock ();
		}

	return	1;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Put a record into the ring by the policy of TheWorks 50-3: an ERROR/FATAL record is synchronous (s_ring$syncerr);
**	after a wait which ran out of time the next ERROR/FATAL records do not wait until the reader takes something, and go
**	into the ring as the others.  Any other record goes into the ring; a pending loss record goes in first; a record which
**	does not fit is not accepted and is counted for the loss record.  A FATAL record is followed by a synchronous flush of
**	all.  When the ring is off (ended meanwhile), or while the crash handler runs (a handler of the program which logs),
**	the record is written synchronously, with no lock and no wait.
**
**  FORMAL PARAMETERS:
**
**	a_ev	- the event of the record (s_util$logbegin(), or the raw one)
**	a_kind	- UTIL$K_LR_REC or UTIL$K_LR_RAW
**	a_out	- the record buffer: <a_ev->pfxlen> octets of room for the prefix, then the body
**	a_blen	- octets of the body
**--
*/
static	void	s_ring$put (
		UTIL$LOGEV	*a_ev,
		unsigned	a_kind,
		char		*a_out,
		unsigned	a_blen
		)
{
uint64_t	l_foot = UTIL$K_LR_RFOOT(a_blen);
int64_t		l_ns = (int64_t) a_ev->ts.tv_sec * 1000000000LL + a_ev->ts.tv_nsec, l_w0;
int		l_iserr = (STS$K_ERROR == a_ev->sev) || (STS$K_FATAL == a_ev->sev), l_ok, l_ms;
int64_t		l_fend = 0;

	/* During or after a crash dump the ring is closed; our own output under us (a handler of the program called inside it):
	** synchronously, with no lock and no wait
	*/
	if ( s_ring$closed () || s_ring$mine () )
		goto	l_sync;

	if ( STS$K_FATAL == a_ev->sev )
		l_fend = s_ring$deadline (s_ring.exitms);		/* One limit for the record and the flush after it	*/

	if ( l_iserr && (UTIL$K_LR_REC == a_kind) && !UTIL$ATOMIC_LOAD(&s_ring.stuck) )
		{
		l_w0 = s_ring$deadline (0);			/* CLOCK_MONOTONIC: a step of the wall clock is not a wait	*/
		l_ok = s_ring$syncerr (a_ev, a_out + a_ev->pfxlen, a_blen, (STS$K_FATAL == a_ev->sev) ? s_ring.exitms : s_ring.waitms);
		l_w0 = s_ring$deadline (0) - l_w0;

		if ( !l_ok )
			goto	l_sync;

		s_ring$lock ();
		if ( (uint64_t) l_w0 > s_ring.st.waitmaxns )
			s_ring.st.waitmaxns = (uint64_t) l_w0;
		s_ring$unlock ();

		if ( (STS$K_FATAL == a_ev->sev) && !UTIL$ATOMIC_LOAD(&s_ring.stuck) && (l_ms = s_ring$msleft (l_fend)) )
			s_ring$wait ((unsigned) l_ms);
		return;
		}

	s_ring$lock ();

	if ( !UTIL$ATOMIC_LOAD(&s_ring.active) )
		{
		s_ring$unlock ();
		goto	l_sync;
		}

	/* A pending loss record goes first; an ordinary record lets the ring drain a bit more before it ends the gap	*/
	if ( s_ring$lossput (l_foot + UTIL$K_RESERVE + (l_iserr ? 0 : s_ring.hyst)) && s_ring$fits (l_foot + (l_iserr ? 0 : UTIL$K_RESERVE)) )
		s_ring$store (a_kind, a_ev->tid, a_ev->cond, l_ns, a_out + a_ev->pfxlen, a_blen);
	else	s_ring$lossadd (a_ev, a_blen, l_ns);

	s_ring$unlock ();

	if ( (STS$K_FATAL == a_ev->sev) && !UTIL$ATOMIC_LOAD(&s_ring.stuck) && (l_ms = s_ring$msleft (l_fend)) )
		s_ring$wait ((unsigned) l_ms);

	return;

l_sync:
	if ( UTIL$K_LR_REC == a_kind )
		s_util$pfxrender (a_out, &a_ev->ts, a_ev->tid, &s_util$pfxc, 0, 0);
	s_util$logwrite (g_logoutput, a_out, (size_t) (a_ev->pfxlen + (int) a_blen));
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The ring is taken down (__util$logring_end) or switched off (the exit handler): what was not written is counted, never
**	dropped silently - the records left in the output buffer and in the ring as not written (errno ETIMEDOUT: UTIL$LOGSTAT
**	ringfail, and the LOGWRERR summary of the next record written synchronously), a staged summary given back, a pending
**	loss record tried once without waiting and else counted.  Then the ring is empty.  (Under both locks.)
**
**  COMPLETION STATUS:
**	The number of records counted as not written (0 - all was out).
**--
*/
static	int	s_ring$tryline (char *a_buf, size_t a_len, size_t *a_sent);

static	uint64_t	s_ring$leftovers (void)
{
int		l_torn, l_n;
uint64_t	l_left = 0, l_oct = 0, l_seq1 = 0, l_seq2 = 0, l_tail;
UTIL$LOGREC	*l_rec;
char		l_line [1 + UTIL$K_PFXMAX + UTIL$K_LOSSBODY];	/* [0]: the room for the "\n" of a torn line	*/
size_t		l_sent;
struct timespec	l_ts;

	/* A summary not out: its counts go back; the summary record itself is one of the records left below	*/
	s_ring$sumback ();

	if ( s_ring.stgw < s_ring.stgn )
		{
		l_left = s_ring.stgn - s_ring.stgw;
		l_oct = s_ring.stglen - s_ring.stgoff;
		l_seq1 = s_ring.stgseq[s_ring.stgw];
		l_seq2 = s_ring.stgseq[s_ring.stgn - 1];
		}

	l_torn = s_ring.stgoff > (s_ring.stgw ? s_ring.stgend[s_ring.stgw - 1] : (uint32_t) s_ring.stgnl);

	for ( l_tail = s_ring.tail; l_tail != s_ring.head; l_tail += l_rec->len )
		{
		l_rec = (UTIL$LOGREC *) (s_ring.buf + (l_tail % s_ring.size));

		if ( UTIL$K_LR_PAD == l_rec->kind )
			continue;

		if ( !l_left++ )
			l_seq1 = l_rec->seq;
		l_seq2 = l_rec->seq;
		l_oct += l_rec->bodylen;
		}

	if ( l_left )
		{
		s_util$wfadd (l_left, l_oct, ETIMEDOUT, l_torn, l_seq1, l_seq2, 1);
		__atomic_add_fetch (&s_ring.o_fail, l_left, __ATOMIC_RELAXED);
		__atomic_add_fetch (&s_ring.o_failoct, l_oct, __ATOMIC_RELAXED);
		}

	/* A loss record which did not find its room: once more, straight to the descriptor; else it is a record not written	*/
	if ( s_ring.loss.count )
		{
		uint64_t	l_lseq = __atomic_fetch_add (&s_ring.seq, 1, __ATOMIC_RELAXED);

		s_util$nowns (&l_ts);
		l_n = s_util$pfxrender (l_line + 1, &l_ts, s_util$gettid (), &s_ring.pfxc, s_ring.flags, l_lseq);
		l_n += s_ring$lossbody (l_line + 1 + l_n);
		s_ring.st.accepted++;
		s_ring.st.lossrecs++;

		if ( s_ring$tryline (l_line, (size_t) l_n, &l_sent) )
			__atomic_add_fetch (&s_ring.o_written, 1, __ATOMIC_RELAXED);
		else	{
			s_util$wfadd (1, (uint64_t) l_n - l_sent, ETIMEDOUT, 0, l_lseq, l_lseq, 1);
			__atomic_add_fetch (&s_ring.o_fail, 1, __ATOMIC_RELAXED);
			__atomic_add_fetch (&s_ring.o_failoct, (uint64_t) l_n - l_sent, __ATOMIC_RELAXED);
			l_left++;
			}

		memset (&s_ring.loss, 0, sizeof(s_ring.loss));
		}

	/* Empty: counted, nothing pending any more	*/
	s_ring.tail = s_ring.head;
	s_ring.nrec = 0;
	s_ring.stgoff = s_ring.stglen;
	s_ring.stgw = s_ring.stgn;
	__atomic_store_n (&s_ring.stgpend, 0, __ATOMIC_RELAXED);
	s_ring.endleft += l_left;

	return	l_left;
}

/* The write-failure summary straight to the log, once, without waiting (the exit handler: maybe nothing is written after it) */
static	void	s_ring$sumtry (void)
{
UTIL$WFAIL	l_snap;
char		l_line [1 + UTIL$K_PFXMAX + UTIL$K_WFBODY];
struct timespec	l_ts;
size_t		l_sent;
int		l_n;

	if ( !UTIL$ATOMIC_LOAD(&s_wfpend) || !UTIL$ATOMIC_CAS(&s_wfbusy, 0, 1) )
		return;

	s_util$wftake (&l_snap);

	if ( l_snap.recs )
		{
		s_util$nowns (&l_ts);
		l_n = s_util$pfxrender (l_line + 1, &l_ts, s_util$gettid (), &s_ring.pfxc, s_ring.flags,
			__atomic_fetch_add (&s_ring.seq, 1, __ATOMIC_RELAXED));
		l_n += s_util$wfbody (l_line + 1 + l_n, &l_snap);

		if ( s_ring$tryline (l_line, (size_t) l_n, &l_sent) )
			s_util$wfdone ();
		else	s_util$wfback (&l_snap);		/* The next synchronous record carries it	*/
		}

	UTIL$ATOMIC_STORE(&s_wfbusy, 0);
}

/*
 * The exit handler: everything out, within the exit limit (not after a crash: the crash handler did it); what is left is
 * counted (s_ring$leftovers) and its summary tried at once, then the ring is off - later records (exit handlers,
 * destructors, other threads) are written synchronously.  Not for exit() from a signal handler which interrupted a log
 * call (not supported: _exit() there).
 */
static	void	s_ring$atexit (void)
{
	if ( !UTIL$ATOMIC_LOAD(&s_ring.active) || UTIL$ATOMIC_LOAD(&s_crashing) )
		return;

	s_ring$wait (s_ring.exitms);

	s_ring$olock ();
	s_ring$lock ();

	if ( UTIL$ATOMIC_LOAD(&s_ring.active) && s_ring$leftovers () )
		s_ring$sumtry ();			/* Nothing may be written after this: the summary now, if the log takes it	*/

	UTIL$ATOMIC_STORE(&s_ring.active, 0);

	s_ring$unlock ();
	s_ring$ounlock ();
}

/* fork(): the locks are taken around it, so the child gets them in a known state (<olock> is held for a write-out only) */
static	UTIL$TLS int	s_ring$forklk;			/* The fork handlers took the locks (not after a crash dump: a crashed thread may hold them)	*/

static	void	s_ring$prefork (void)
{
	if ( !(s_ring$forklk = !s_ring$closed ()) )
		return;

	s_ring$olock ();
	s_ring$lock ();
}

static	void	s_ring$postfork (void)
{
	if ( !s_ring$forklk )
		return;

	s_ring$unlock ();
	s_ring$ounlock ();
}

/* Back to the state of a ring which is off (under both locks) */
static	void	s_ring$clear (void)
{
	UTIL$ATOMIC_STORE(&s_ring.active, 0);
	free (s_ring.buf);
	free (s_ring.stg);
	s_ring.buf = NULL;
	s_ring.stg = NULL;
	s_ring$fdreset ();
	__atomic_store_n (&s_ring.head, 0, __ATOMIC_RELAXED);
	s_ring.tail = s_ring.nrec = 0;
	s_ring.stglen = s_ring.stgoff = s_ring.stgn = s_ring.stgw = 0;
	s_ring.stgnl = 0;
	s_ring.stgsumi = -1;
	s_ring.sumpend = 0;
	__atomic_store_n (&s_ring.rtail, 0, __ATOMIC_RELAXED);
	__atomic_store_n (&s_ring.instore, 0, __ATOMIC_RELAXED);
	__atomic_store_n (&s_ring.stgpend, 0, __ATOMIC_RELAXED);
	UTIL$ATOMIC_STORE(&s_ring.stuck, 0);
	memset (&s_ring.loss, 0, sizeof(s_ring.loss));
}

/* The child drops the records of the parent and logs synchronously: the parent writes them, the child knows nothing of the parent's loop */
static	void	s_ring$child (void)
{
	if ( UTIL$ATOMIC_LOAD(&s_ring.active) && s_ring$forklk )
		{
		s_ring$clear ();
		memset (&s_ring.st, 0, sizeof(s_ring.st));
		__atomic_store_n (&s_ring.o_written, 0, __ATOMIC_RELAXED);
		__atomic_store_n (&s_ring.o_wroctets, 0, __ATOMIC_RELAXED);
		__atomic_store_n (&s_ring.o_partial, 0, __ATOMIC_RELAXED);
		__atomic_store_n (&s_ring.o_eagain, 0, __ATOMIC_RELAXED);
		__atomic_store_n (&s_ring.o_fail, 0, __ATOMIC_RELAXED);
		__atomic_store_n (&s_ring.o_failoct, 0, __ATOMIC_RELAXED);
		}

	s_ring$postfork ();
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	One line (the loss record at the end of the ring) written without blocking (under <olock>).  A torn line is ended
**	by a "\n" in the same write; when the write does not take it, the line is wanted ended again.
**
**  FORMAL PARAMETERS:
**
**	a_buf	- the line starts at a_buf + 1: a_buf[0] is the room for the "\n"
**	a_len	- the length of the line, octets (at most PIPE_BUF - 1)
**	a_sent	- receives the octets of the line which went out
**
**  COMPLETION STATUS:
**	1 - the line went out in full, 0 - not.
**--
*/
static	int	s_ring$tryline (
		char		*a_buf,
		size_t		a_len,
		size_t		*a_sent
		)
{
ssize_t		l_n;
size_t		l_len;
struct pollfd	l_pfd;
int		l_kind = s_ring$fdkind (), l_nl;
const char	*l_p;

	*a_sent = 0;

	if ( UTIL$K_FD_PIPE == l_kind )
		{
		l_pfd.fd = s_ring.fd;
		l_pfd.events = POLLOUT;
		l_pfd.revents = 0;

		if ( s_ring.wpoll && ((0 >= poll (&l_pfd, 1, 0)) || !(l_pfd.revents & POLLOUT)) )
			return	0;
		}

	l_nl = (UTIL$K_FD_DGRAM != l_kind) && UTIL$ATOMIC_LOAD(&s_wftorn) && UTIL$ATOMIC_CAS(&s_wftorn, 1, 0);
	a_buf[0] = '\n';
	l_p = a_buf + 1 - l_nl;

	l_len = a_len + l_nl;

	if ( (UTIL$K_FD_SOCK == l_kind) && s_ring.wpoll )	/* Darwin, a blocking socket: see s_ring$fdkind()	*/
		{
		if ( !s_ring$sockready () )
			{
			if ( l_nl )
				UTIL$ATOMIC_STORE(&s_wftorn, 1);
			return	0;
			}

		l_len = $MIN(l_len, (size_t) s_ring.wlowat);
		}

	l_n = ((UTIL$K_FD_SOCK == l_kind) || (UTIL$K_FD_DGRAM == l_kind)) ? send (s_ring.wfd, l_p, l_len, MSG_DONTWAIT)
		: write (s_ring.wfd, l_p, l_len);		/* A pipe: shorter than PIPE_BUF, all or nothing	*/

	if ( l_n <= 0 )
		{
		if ( l_nl )
			UTIL$ATOMIC_STORE(&s_wftorn, 1);
		return	0;
		}

	*a_sent = ((size_t) l_n > (size_t) l_nl) ? (size_t) l_n - l_nl : 0;

	if ( *a_sent < a_len )
		UTIL$ATOMIC_STORE(&s_wftorn, 1);			/* Nothing of it, or a part: a torn line again	*/

	return	*a_sent == a_len;
}


/*
 * The crash dump (the owner's decisions of 07 and 08-DEC-2026).  Only on a truly fatal path: the action the program had for
 * the signal is the default one (or SIG_IGN, for a real fault or trap), or the signal is SIGABRT without a handler of the program.
 * SIGTRAP is raised again after the dump: on x86 int3 has moved past the instruction, a return would go on running.
 * The records still in the ring are written to the log, then the line %UTILS-F-LOGCRASH, then the default action: the core
 * dump and the exit status are those without the ring.  A signal with a handler of the program goes plainly to that
 * handler, with no dump: a program with its own fatal-signal handler calls __util$logcrash() in it (before _exit() or
 * abort()).  After a dump the ring is closed for good: the records are written synchronously from then on.
 *
 * Async-signal-safe: no lock, no malloc, no formatting library - write(2)/send(2) of the text the records already are
 * (s_ring$store() renders it at the call), poll(2) and clock_gettime() for the time limit, hand-made digits for the line of
 * its own.  The writes do not wait past the limit: a pipe or terminal through a non-blocking descriptor of its own (Linux;
 * else the shared one is set non-blocking for the dump) in pieces of at most PIPE_BUF, a socket with MSG_DONTWAIT; SIGPIPE is
 * ignored meanwhile.  The time: up to 200 ms for a thread which writes the ring out to stop, then exitms for the dump and
 * the line.  (A write(2) to a regular file on a stuck network file system may still block: that is not polled.)  The handler
 * runs on an alternate stack where the thread has one: the thread of __util$logring_init() and of __util$logring_thread()
 * get one, unless they had one already.
 */
#define	UTIL$K_CRASHSTK		(64 * 1024)
#define	UTIL$K_CRASHNSIG	6
#define	UTIL$K_CRASHWAITMS	200

#ifndef	MSG_NOSIGNAL
#define	MSG_NOSIGNAL	0				/* Darwin: SIGPIPE is ignored during the dump anyway	*/
#endif

enum	{
	UTIL$K_CR_NONE = 0,			/* s_crashing: the ring works					*/
	UTIL$K_CR_DUMP,				/* A dump is under way						*/
	UTIL$K_CR_CLOSED,			/* Dumped: the ring is closed for good				*/
	UTIL$K_CR_ENDING			/* __util$logring_end() takes the ring down: no dump		*/
};

static const int	s_crash$sigs [UTIL$K_CRASHNSIG] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT };
static struct sigaction	s_crash$old [UTIL$K_CRASHNSIG];		/* The actions the program had before (set by the install only)	*/
static uintptr_t	s_crash$tkey;				/* Atomic: the thread which dumps		*/
static uintptr_t	s_crash$inittkey;			/* The thread which installed the handlers	*/
static int		s_crash$on;				/* The handlers are installed (<both locks>)	*/
static pthread_key_t	s_crash$key;				/* The alternate stack of a thread (freed at its exit)	*/
static pthread_once_t	s_crash$once = PTHREAD_ONCE_INIT;

/* The thread id for the LOGCRASH line: the system call where there is one, the cached id elsewhere */
static	unsigned	s_crash$gettid (void)
{
#if	defined(__linux__)
	return	(unsigned) syscall (SYS_gettid);
#else
	return	s_util$tid;
#endif
}

/* How the log descriptor is written in the handler: the kind (UTIL$K_FD_*), a descriptor which does not block */
typedef struct util_crashfd_t {
	int		fd;			/* Written to							*/
	int		kind;
	int		own;			/* <fd> was opened here (closed at the end)			*/
	int		oldfl;			/* The flags of the shared descriptor set non-blocking here, -1 - not	*/
} UTIL$CRASHFD;

static	void	s_crash$fdopen (
		UTIL$CRASHFD	*a_cf
		)
{
struct stat	l_st;
int		l_type = 0, l_fl;
socklen_t	l_tl = sizeof(l_type);

	a_cf->fd = g_logoutput;
	a_cf->own = 0;
	a_cf->oldfl = -1;
	a_cf->kind = UTIL$K_FD_PIPE;

	if ( fstat (a_cf->fd, &l_st) )
		return;

	if ( S_ISREG(l_st.st_mode) || S_ISBLK(l_st.st_mode) )
		{
		a_cf->kind = UTIL$K_FD_PLAIN;
		return;
		}

	if ( S_ISSOCK(l_st.st_mode) )
		{
		a_cf->kind = (!getsockopt (a_cf->fd, SOL_SOCKET, SO_TYPE, &l_type, &l_tl) && ((SOCK_DGRAM == l_type) || (SOCK_SEQPACKET == l_type)))
			? UTIL$K_FD_DGRAM : UTIL$K_FD_SOCK;
#ifdef	__APPLE__
		if ( UTIL$K_FD_DGRAM == a_cf->kind )	/* Darwin: send(MSG_DONTWAIT) to a blocking stream socket waits, so	*/
#endif							/* it is made non-blocking for the dump as below	*/
		return;
		}

#ifdef	__linux__
	/* A pipe, a terminal: "/proc/self/fd/<n>" by hand, opened non-blocking - a new open file description.  Not the
	** master of a pseudo-terminal (/dev/ptmx, 5:2): opening that again makes a new pseudo-terminal
	*/
	if ( !(S_ISCHR(l_st.st_mode) && (5 == ((l_st.st_rdev >> 8) & 0xfff)) && (2 == (l_st.st_rdev & 0xff))) )
		{
		char	l_path [32] = "/proc/self/fd/";
		int	l_n = 14, l_fd;

		l_n += s_util$dec (l_path + l_n, (uint64_t) a_cf->fd);
		l_path[l_n] = '\0';

		if ( 0 <= (l_fd = open (l_path, O_WRONLY | O_NONBLOCK | O_NOCTTY | O_CLOEXEC)) )
			{
			a_cf->fd = l_fd;
			a_cf->own = 1;
			return;
			}
		}
#endif

	/* No descriptor of its own: the shared one non-blocking for the dump, put back after	*/
	if ( (0 <= (l_fl = fcntl (a_cf->fd, F_GETFL))) && !(l_fl & O_NONBLOCK) && !fcntl (a_cf->fd, F_SETFL, l_fl | O_NONBLOCK) )
		a_cf->oldfl = l_fl;
}

static	void	s_crash$fdclose (
	const UTIL$CRASHFD	*a_cf
		)
{
	if ( a_cf->own )
		close (a_cf->fd);
	else if ( 0 <= a_cf->oldfl )
		fcntl (a_cf->fd, F_SETFL, a_cf->oldfl);
}

/*
 * Write one piece (a record, or a part of one): poll() for POLLOUT, then at most PIPE_BUF to a pipe or a terminal,
 * MSG_DONTWAIT|MSG_NOSIGNAL to a socket, until <a_end> (CLOCK_MONOTONIC ns).  Returns the octets written.
 */
static	size_t	s_crash$write (
	const UTIL$CRASHFD	*a_cf,
	const char		*a_p,
		size_t		a_len,
		int64_t		a_end
		)
{
size_t		l_done = 0, l_piece;
ssize_t		l_n;
struct pollfd	l_pfd;
int		l_ms;

	while ( l_done < a_len )
		{
		if ( !(l_ms = s_ring$msleft (a_end)) )
			break;

		l_pfd.fd = a_cf->fd;
		l_pfd.events = POLLOUT;
		l_pfd.revents = 0;
		if ( 0 >= poll (&l_pfd, 1, l_ms) )
			continue;

		l_piece = a_len - l_done;

		if ( (UTIL$K_FD_SOCK == a_cf->kind) || (UTIL$K_FD_DGRAM == a_cf->kind) )
			l_n = send (a_cf->fd, a_p + l_done, l_piece, MSG_DONTWAIT | MSG_NOSIGNAL);
		else	{
			if ( UTIL$K_FD_PIPE == a_cf->kind )
				l_piece = $MIN(l_piece, (size_t) PIPE_BUF);
			l_n = write (a_cf->fd, a_p + l_done, l_piece);
			}

		if ( 0 > l_n )
			{
			if ( (EINTR == errno) || (EAGAIN == errno) || (EWOULDBLOCK == errno) )
				continue;
#ifdef	__APPLE__
			if ( ENOBUFS == errno )			/* A full AF_UNIX receiver: poll() does not wait for it	*/
				{
				poll (NULL, 0, 1);
				continue;
				}
#endif
			break;
			}

		l_done += (size_t) l_n;
		}

	return	l_done;
}

/*
 * "DD-MM-YYYY HH:MM:SS.mmm <tid> " (with the options of the ring) of now, in the local time by the offset the last prefix
 * rendered left (s_util$tzoff: after a change of the daylight saving time it is right once a record was logged); no
 * localtime_r() here.  Returns the length.
 */
static	int	s_crash$prefix (
		char		*a_out,
		unsigned	a_tid,
		uint64_t	a_seq
		)
{
struct timespec	l_ts;
int64_t		l_t, l_z, l_era, l_doe, l_yoe, l_y, l_doy, l_mp, l_d, l_m, l_sod;
unsigned	l_v [5], l_frac;
int		l_n = 0, l_k, l_i, l_dig;
char		l_tmp [24];

	clock_gettime (CLOCK_REALTIME, &l_ts);
	l_t = (int64_t) l_ts.tv_sec + __atomic_load_n (&s_util$tzoff, __ATOMIC_RELAXED);
	l_z = (l_t >= 0) ? l_t / 86400 : (l_t - 86399) / 86400;
	l_sod = l_t - l_z * 86400;

	/* The civil date of a day count (H. Hinnant's days -> civil) */
	l_z += 719468;
	l_era = ((l_z >= 0) ? l_z : l_z - 146096) / 146097;
	l_doe = l_z - l_era * 146097;
	l_yoe = (l_doe - l_doe / 1460 + l_doe / 36524 - l_doe / 146096) / 365;
	l_y = l_yoe + l_era * 400;
	l_doy = l_doe - (365 * l_yoe + l_yoe / 4 - l_yoe / 100);
	l_mp = (5 * l_doy + 2) / 153;
	l_d = l_doy - (153 * l_mp + 2) / 5 + 1;
	l_m = (l_mp < 10) ? l_mp + 3 : l_mp - 9;
	l_y += (l_m <= 2);

	l_v[0] = (unsigned) l_d;
	l_v[1] = (unsigned) l_m;
	l_v[2] = (unsigned) (l_sod / 3600);
	l_v[3] = (unsigned) (l_sod / 60 % 60);
	l_v[4] = (unsigned) (l_sod % 60);

	a_out[l_n++] = (char) ('0' + l_v[0] / 10);
	a_out[l_n++] = (char) ('0' + l_v[0] % 10);
	a_out[l_n++] = '-';
	a_out[l_n++] = (char) ('0' + l_v[1] / 10);
	a_out[l_n++] = (char) ('0' + l_v[1] % 10);
	a_out[l_n++] = '-';
	l_n += s_util$dec (a_out + l_n, (uint64_t) l_y);
	a_out[l_n++] = ' ';

	for ( l_i = 2; l_i < 5; l_i++ )
		{
		a_out[l_n++] = (char) ('0' + l_v[l_i] / 10);
		a_out[l_n++] = (char) ('0' + l_v[l_i] % 10);
		a_out[l_n++] = (l_i < 4) ? ':' : '.';
		}

	l_dig = (s_ring.flags & UTIL$M_LOGRING_USEC) ? 6 : 3;
	l_frac = (unsigned) ((6 == l_dig) ? l_ts.tv_nsec / 1000 : l_ts.tv_nsec / 1000000);
	l_k = s_util$dec (l_tmp, l_frac);
	for ( l_i = l_k; l_i < l_dig; l_i++ )
		a_out[l_n++] = '0';
	memcpy (a_out + l_n, l_tmp, (size_t) l_k);
	l_n += l_k;
	a_out[l_n++] = ' ';

	l_k = s_util$dec (l_tmp, a_tid);
	for ( l_i = l_k; l_i < 6; l_i++ )
		a_out[l_n++] = ' ';
	memcpy (a_out + l_n, l_tmp, (size_t) l_k);
	l_n += l_k;
	a_out[l_n++] = ' ';

	if ( s_ring.flags & UTIL$M_LOGRING_SEQ )
		{
		a_out[l_n++] = '#';
		l_n += s_util$dec (a_out + l_n, a_seq);
		a_out[l_n++] = ' ';
		}

	return	l_n;
}

/* Append a literal, and a number when <a_withval> - the line of LOGCRASH, by hand */
static	int	s_crash$cat (
		char		*a_out,
		int		a_n,
	const char		*a_lit,
		uint64_t	a_val,
		int		a_withval
		)
{
	while ( *a_lit )
		a_out[a_n++] = *a_lit++;

	if ( a_withval )
		a_n += s_util$dec (a_out + a_n, a_val);

	return	a_n;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Write out the ring in a crash (s_crashing is UTIL$K_CR_DUMP, ours): the rest of the output buffer and the committed
**	records of the ring, in order, each whole or the dump stops there; one record per send() to a datagram socket.  Each ring
**	record is checked first (its length, its place, its body); at the first which is not sound the dump stops.  A record a
**	thread was storing at the moment is not written, only counted.  Then the line "%UTILS-F-LOGCRASH, signal N: M record(s)
**	(O octets) written from the log ring, K not complete" (", L not written in time" when the limit cut the dump).
**
**  FORMAL PARAMETERS:
**
**	a_sig	- the signal (0 - __util$logcrash() with no signal)
**	a_self	- the key of the calling thread
**--
*/
static	void	s_crash$dump (
		int		a_sig,
		uintptr_t	a_self
		)
{
UTIL$CRASHFD	l_cf;
int64_t		l_end, l_wend;
uint64_t	l_pos, l_head, l_m = 0, l_o = 0, l_l = 0, l_k = 0, l_off;
uint32_t	l_i, l_start, l_stop = 0;
size_t		l_w;
UTIL$LOGREC	*l_rec;
char		l_line [256];
uintptr_t	l_own;
int		l_n, l_dg;

	/* A thread writing the ring out stops at its next step (s_ring$out() sees s_crashing)	*/
	l_wend = s_ring$deadline (UTIL$K_CRASHWAITMS);
	while ( (l_own = __atomic_load_n (&s_ring.owner, __ATOMIC_SEQ_CST)) && (l_own != a_self) && s_ring$msleft (l_wend) )
		poll (NULL, 0, 1);

	l_end = s_ring$deadline (s_ring.exitms);
	s_crash$fdopen (&l_cf);
	l_dg = (UTIL$K_FD_DGRAM == l_cf.kind);

	if ( !l_dg && UTIL$ATOMIC_LOAD(&s_wftorn) && (1 == s_crash$write (&l_cf, "\n", 1, l_end)) )
		UTIL$ATOMIC_STORE(&s_wftorn, 0);

	/* The output buffer: the records not written yet, each from where it is, whole	*/
	for ( l_i = s_ring.stgw; (l_i < s_ring.stgn) && (l_i < UTIL$K_STGREC) && !l_stop; l_i++ )
		{
		l_start = $MAX(s_ring.stgoff, l_i ? s_ring.stgend[l_i - 1] : 0);

		if ( (s_ring.stgend[l_i] < l_start) || (s_ring.stgend[l_i] > UTIL$K_STGSZ) )
			{
			l_stop = 1;				/* Not sound: the rest is counted, nothing written past the gap	*/
			l_l += s_ring.stgn - l_i;
			break;
			}

		if ( l_dg && !l_i && s_ring.stgnl && (l_start < 1) )
			l_start = 1;				/* No "\n" in a datagram	*/

		l_w = s_crash$write (&l_cf, s_ring.stg + l_start, s_ring.stgend[l_i] - l_start, l_end);
		l_o += l_w;

		if ( l_start + l_w == s_ring.stgend[l_i] )
			l_m++;
		else	{
			l_stop = 1;
			l_l += s_ring.stgn - l_i;
			if ( l_w )
				UTIL$ATOMIC_STORE(&s_wftorn, 1);
			}
		}

	if ( !l_stop && (s_ring.stgn > $MAX(s_ring.stgw, (uint32_t) UTIL$K_STGREC)) )	/* Not sound: past the table, counted (once)	*/
		l_l += s_ring.stgn - $MAX(s_ring.stgw, (uint32_t) UTIL$K_STGREC);

	/* The committed records of the ring, from where the output buffer was filled up to; each checked	*/
	l_head = __atomic_load_n (&s_ring.head, __ATOMIC_ACQUIRE);

	for ( l_pos = __atomic_load_n (&s_ring.rtail, __ATOMIC_ACQUIRE); l_pos < l_head; l_pos += l_rec->len )
		{
		l_off = l_pos % s_ring.size;
		l_rec = (UTIL$LOGREC *) (s_ring.buf + l_off);

		/* A PAD at the end of the ring may be shorter than a header: only its <len> and <kind> (8 octets) are there	*/
		if ( (l_off + 8 > s_ring.size) || !l_rec->len || (l_rec->len & 7) || (l_off + l_rec->len > s_ring.size)
			|| (l_pos + l_rec->len > l_head)
			|| ((UTIL$K_LR_PAD != l_rec->kind) && ((l_off + UTIL$K_LR_HDR > s_ring.size) || (UTIL$K_LR_HDR + l_rec->bodylen > l_rec->len))) )
			{
			l_k++;					/* Not sound: no walk past it	*/
			break;
			}

		if ( UTIL$K_LR_PAD == l_rec->kind )
			continue;

		if ( l_stop )
			{
			l_l++;
			continue;
			}

		l_w = s_crash$write (&l_cf, (const char *) (l_rec + 1), l_rec->bodylen, l_end);
		l_o += l_w;

		if ( l_w == l_rec->bodylen )
			l_m++;
		else	{
			l_stop = 1;
			l_l++;
			if ( l_w )
				UTIL$ATOMIC_STORE(&s_wftorn, 1);
			}
		}

	__atomic_store_n (&s_ring.dumped, l_m, __ATOMIC_RELAXED);
	__atomic_store_n (&s_ring.dumpoctets, l_o, __ATOMIC_RELAXED);

	/* The line of its own; a torn line is ended first	*/
	l_n = 0;
	if ( !l_dg && UTIL$ATOMIC_LOAD(&s_wftorn) )
		l_line[l_n++] = '\n';
	l_n += s_crash$prefix (l_line + l_n, s_crash$gettid (), __atomic_fetch_add (&s_ring.seq, 1, __ATOMIC_RELAXED));
	l_n = s_crash$cat (l_line, l_n, "%UTILS-F-LOGCRASH, signal ", (uint64_t) a_sig, 1);
	l_n = s_crash$cat (l_line, l_n, ": ", l_m, 1);
	l_n = s_crash$cat (l_line, l_n, " record(s) (", l_o, 1);
	l_n = s_crash$cat (l_line, l_n, " octets) written from the log ring, ", l_k + (uint64_t) __atomic_load_n (&s_ring.instore, __ATOMIC_ACQUIRE), 1);
	l_n = s_crash$cat (l_line, l_n, " not complete", 0, 0);

	if ( l_l )
		{
		l_n = s_crash$cat (l_line, l_n, ", ", l_l, 1);
		l_n = s_crash$cat (l_line, l_n, " not written in time", 0, 0);
		}

	l_line[l_n++] = '\n';

	if ( (size_t) l_n == s_crash$write (&l_cf, l_line, (size_t) l_n, l_end) )
		UTIL$ATOMIC_STORE(&s_wftorn, 0);

	s_crash$fdclose (&l_cf);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The crash dump of the log ring, for a fatal-signal handler of the program (before its _exit() or abort()) - the same
**	the library's own handler makes on a fatal path.  Async-signal-safe.  Once per process: the first caller dumps, with
**	SIGPIPE ignored meanwhile (a pending SIGPIPE of the dump is dropped); a caller in another thread meanwhile waits for it,
**	at most exitms + 200 ms.  After it the ring is closed for good: the records are written synchronously.
**
**  FORMAL PARAMETERS:
**
**	a_sig	- the signal, for the LOGCRASH line (0 - none)
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- the dump is written (by this call or another), or the ring is off (nothing to write);
**	UTIL$_LOGCLOSED	- the ring was closed before by a dump;
**	UTIL$_LOGNOTSUP	- Windows.
**--
*/
unsigned	__util$logcrash (
		int		a_sig
		)
{
long		l_st = UTIL$K_CR_NONE;
uintptr_t	l_self = s_util$tkey ();
struct sigaction l_ign, l_oldpipe;
int64_t		l_wend;

	if ( !__atomic_compare_exchange_n (&s_crashing, &l_st, UTIL$K_CR_DUMP, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST) )
		{
		if ( UTIL$K_CR_CLOSED == l_st )
			return	UTIL$_LOGCLOSED;

		if ( (UTIL$K_CR_DUMP == l_st) && (__atomic_load_n (&s_crash$tkey, __ATOMIC_SEQ_CST) != l_self) )
			{
			l_wend = s_ring$deadline (s_ring.exitms + UTIL$K_CRASHWAITMS);
			while ( (UTIL$K_CR_DUMP == __atomic_load_n (&s_crashing, __ATOMIC_SEQ_CST)) && s_ring$msleft (l_wend) )
				poll (NULL, 0, 1);
			}

		return	STS$K_SUCCESS;				/* Being taken down by __util$logring_end(), or ours under way	*/
		}

	/* The CAS above and the owner word are sequentially consistent: of "a drainer takes <olock>, then looks at s_crashing"
	** and "the dump sets s_crashing, then looks at the owner" at least one sees the other
	*/
	__atomic_store_n (&s_crash$tkey, l_self, __ATOMIC_SEQ_CST);

	if ( !UTIL$ATOMIC_LOAD(&s_ring.active) || !s_ring.buf || !s_ring.stg )
		{
		__atomic_store_n (&s_crashing, UTIL$K_CR_CLOSED, __ATOMIC_SEQ_CST);
		return	STS$K_SUCCESS;
		}

	memset (&l_ign, 0, sizeof(l_ign));
	l_ign.sa_handler = SIG_IGN;
	sigaction (SIGPIPE, &l_ign, &l_oldpipe);		/* Also drops a pending SIGPIPE	*/

	s_crash$dump (a_sig, l_self);

	/* A SIGPIPE of the dump stays pending while a handler blocks the signals (Linux keeps a blocked ignored signal):
	** setting SIG_IGN once more drops it, then the program's action comes back
	*/
	sigaction (SIGPIPE, &l_ign, NULL);
	sigaction (SIGPIPE, &l_oldpipe, NULL);

	__atomic_store_n (&s_crashing, UTIL$K_CR_CLOSED, __ATOMIC_SEQ_CST);

	return	STS$K_SUCCESS;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The fatal-signal handler of the log ring (SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT):
**	- a handler of the program for the signal: called plainly, with the original siginfo and context (SA_RESETHAND honoured),
**	  no dump - the program decides; it may call __util$logcrash();
**	- SIG_IGN and not a real fault (kill(), raise()): nothing, as before;
**	- the default action, a really faulting SIG_IGN, SIGABRT without a handler: the dump (__util$logcrash), then the
**	  default action - a fault comes again at the return, anything else is raised again.
**
**  FORMAL PARAMETERS:
**
**	a_sig	- the signal
**	a_si	- its information
**	a_uc	- the context
**--
*/
static	void	s_crash$handler (
		int		a_sig,
		siginfo_t	*a_si,
		void		*a_uc
		)
{
int		l_idx, l_errno = errno, l_kern, l_fault;
struct sigaction l_act;

	/* l_kern: sent by the kernel for the instruction (si_code > 0): an ignored one still kills.  l_fault: the instruction
	** runs again on return and faults again under SIG_DFL - but a SIGTRAP (int3 on x86) has already moved past it, so it is
	** raised once more instead
	*/
	l_kern = (SIGABRT != a_sig) && a_si && (a_si->si_code > 0);
	l_fault = l_kern && (SIGTRAP != a_sig);

	for ( l_idx = 0; (l_idx < UTIL$K_CRASHNSIG) && (s_crash$sigs[l_idx] != a_sig); l_idx++ )
		;

	l_act = s_crash$old[$MIN(l_idx, UTIL$K_CRASHNSIG - 1)];

	if ( (l_idx < UTIL$K_CRASHNSIG) && ((l_act.sa_flags & SA_SIGINFO) ? (NULL != l_act.sa_sigaction)
		: ((SIG_DFL != l_act.sa_handler) && (SIG_IGN != l_act.sa_handler))) )
		{
		if ( l_act.sa_flags & SA_RESETHAND )
			signal (a_sig, SIG_DFL);

		errno = l_errno;

		if ( l_act.sa_flags & SA_SIGINFO )
			l_act.sa_sigaction (a_sig, a_si, a_uc);
		else	l_act.sa_handler (a_sig);

		return;
		}

	if ( (l_idx < UTIL$K_CRASHNSIG) && !(l_act.sa_flags & SA_SIGINFO) && (SIG_IGN == l_act.sa_handler) && !l_kern )
		return;

	__util$logcrash (a_sig);

	signal (a_sig, SIG_DFL);
	errno = l_errno;

#ifdef	__APPLE__
	/* Darwin gives a SIGBUS sent by kill()/raise() si_code 2 and a SIGTRAP 1: it is not told from a fault.  Raised again in
	** every case: after a fault the signal waits (blocked in the handler) and kills before the instruction runs again
	*/
	(void) l_fault;
	raise (a_sig);
#else
	if ( !l_fault )
		raise (a_sig);
#endif
}

/*
 * The alternate stack of a thread is let go at its exit (or by __util$logring_end()).  If it is still the stack of the
 * thread and cannot be taken off (in use; Darwin: after a siglongjmp() out of a handler which ran on it the kernel still
 * takes it as in use - SS_ONSTACK is not shown, SS_DISABLE fails with EPERM), it is left to the thread, not freed: a signal
 * delivered to freed memory kills the process with SIGILL (macOS), or overwrites the heap
 */
static	void	s_crash$altfree (
		void		*a_stack
		)
{
stack_t	l_cur, l_off;

	if ( !a_stack )
		return;

	if ( !sigaltstack (NULL, &l_cur) && (l_cur.ss_sp == a_stack) && !(l_cur.ss_flags & SS_DISABLE) )
		{
		memset (&l_off, 0, sizeof(l_off));
		l_off.ss_flags = SS_DISABLE;

		if ( (l_cur.ss_flags & SS_ONSTACK) || sigaltstack (&l_off, NULL) )
			return;				/* Left registered, not freed: one stack per such thread at most	*/
		}

	free (a_stack);
}

static	void	s_crash$keyinit (void)
{
	pthread_key_create (&s_crash$key, s_crash$altfree);
}

/* An alternate stack for the calling thread, unless it has one (of the program, of a sanitizer); 0 - done */
static	int	s_crash$altstack (void)
{
stack_t	l_cur, l_ss;
void	*l_stack;

	pthread_once (&s_crash$once, s_crash$keyinit);

	if ( pthread_getspecific (s_crash$key) )
		return	0;

	if ( sigaltstack (NULL, &l_cur) )
		return	-1;

	if ( !(l_cur.ss_flags & SS_DISABLE) )
		return	0;				/* The thread has one: the handler runs on it	*/

	if ( !(l_stack = malloc (UTIL$K_CRASHSTK)) )
		return	-1;

	l_ss.ss_sp = l_stack;
	l_ss.ss_size = UTIL$K_CRASHSTK;
	l_ss.ss_flags = 0;

	if ( sigaltstack (&l_ss, NULL) || pthread_setspecific (s_crash$key, l_stack) )
		{
		free (l_stack);
		return	-1;
		}

	return	0;
}

/* Is the action of <a_sig> the crash handler? */
static	int	s_crash$ours (
		int		a_sig
		)
{
struct sigaction l_cur;

	return	!sigaction (a_sig, NULL, &l_cur) && (l_cur.sa_flags & SA_SIGINFO) && (l_cur.sa_sigaction == s_crash$handler);
}

/* Install the handlers and the alternate stack of the caller (by __util$logring_init(), under both locks); 0 - done */
static	int	s_crash$install (void)
{
struct sigaction l_sa;
int		l_i;

	if ( s_crash$on )
		return	0;

	if ( s_crash$altstack () )
		return	-1;

	memset (&l_sa, 0, sizeof(l_sa));
	l_sa.sa_sigaction = s_crash$handler;
	l_sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
	sigfillset (&l_sa.sa_mask);

	for ( l_i = 0; l_i < UTIL$K_CRASHNSIG; l_i++ )
		if ( !s_crash$ours (s_crash$sigs[l_i]) )
			sigaction (s_crash$sigs[l_i], &l_sa, &s_crash$old[l_i]);

	s_crash$inittkey = s_util$tkey ();
	s_crash$on = 1;

	return	0;
}

/* Put back what the program had (__util$logring_end()): only where the action is still ours; the alternate stack only in its thread */
static	void	s_crash$remove (void)
{
int	l_i;
void	*l_stack;

	if ( !s_crash$on )
		return;

	for ( l_i = 0; l_i < UTIL$K_CRASHNSIG; l_i++ )
		if ( s_crash$ours (s_crash$sigs[l_i]) )
			sigaction (s_crash$sigs[l_i], &s_crash$old[l_i], NULL);

	if ( (s_util$tkey () == s_crash$inittkey) && (l_stack = pthread_getspecific (s_crash$key)) )
		{
		pthread_setspecific (s_crash$key, NULL);
		s_crash$altfree (l_stack);
		}

	s_crash$on = 0;
}

#endif	/* !_WIN32 */

/*
 * A new log descriptor: with the ring on, what waits goes out to the old one first (within the exit limit; what is left goes
 * to the new one), and the output takes the new one under its lock.  With the ring off - just the assignment, as before.
 */
static	void	s_util$setfd (
		int		a_fd
		)
{
#ifndef	_WIN32
	if ( UTIL$ATOMIC_LOAD(&s_ring.active) )
		{
		/* A dump (the ring is closed), or our own output under us: only the descriptor - the records are synchronous, or the
		** output takes it at its next write
		*/
		if ( s_ring$closed () || s_ring$mine () )
			{
			g_logoutput = a_fd;
			return;
			}

		__util$logflush (0);

		s_ring$olock ();
		g_logoutput = a_fd;
		s_ring$fdreset ();
		s_ring.fswitch = 1;			/* A record in part to the old one goes whole to the new one	*/
		s_ring$ounlock ();

		return;
		}
#endif

	g_logoutput = a_fd;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Start a record: the event (time, thread id, code, severity) and its prefix.  The synchronous output renders the
**	prefix into <a_out> as before (s_util$prefix()); with the ring on, the time is CLOCK_REALTIME at the call and the
**	prefix is only reserved - the octets it will take are left in <a_out>, so the record is laid out (and cut) the same.
**
**  FORMAL PARAMETERS:
**
**	a_out	- the record buffer, at least UTIL$K_PFXMAX octets
**	a_ev	- receives the event
**	a_sev	- the severity, STS$K_*
**	a_cond	- the condition value, 0 - none
**	a_fac	- the facility name of a $LOG* record, NULL - none
**
**  COMPLETION STATUS:
**	The octets of the prefix at the start of <a_out>.
**--
*/
static	int	s_util$logbegin (
		char		*a_out,
		UTIL$LOGEV	*a_ev,
		unsigned	a_sev,
		unsigned	a_cond,
	const char		*a_fac
		)
{
	a_ev->sev = a_sev;
	a_ev->cond = a_cond;
	a_ev->fac = a_fac;

#ifndef	_WIN32
	if ( UTIL$ATOMIC_LOAD(&s_ring.active) )
		{
		clock_gettime (CLOCK_REALTIME, &a_ev->ts);
		a_ev->tid = s_util$gettid ();
		a_ev->ring = 1;
		a_ev->pfxlen = s_util$pfxlen (a_ev->tid);
		memset (a_out, ' ', (size_t) a_ev->pfxlen);	/* Not read by the ring; a defined content for whoever else looks at <a_out>	*/

		return	a_ev->pfxlen;
		}
#endif

	a_ev->ring = 0;

	return	a_ev->pfxlen = s_util$prefix (a_out);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	End a record started by s_util$logbegin(): the synchronous output writes it, the ring takes its body.
**
**  FORMAL PARAMETERS:
**
**	a_out	- the record, the prefix (rendered or reserved) included
**	a_olen	- its length, octets
**	a_ev	- the event of s_util$logbegin()
**--
*/
static	void	s_util$logsink (
		char		*a_out,
		int		a_olen,
		UTIL$LOGEV	*a_ev
		)
{
#ifndef	_WIN32
	if ( a_ev->ring )
		{
		s_ring$put (a_ev, UTIL$K_LR_REC, a_out, (unsigned) (a_olen - a_ev->pfxlen));
		return;
		}
#else
	(void) a_ev;
#endif

	s_util$logwrite (g_logoutput, a_out, (size_t) a_olen);
}

/* A line without a prefix (__util$out(), the lines of $DUMPHEX): the synchronous output writes it, the ring takes it with its event */
static	void	s_util$lograw (
		char		*a_out,
		int		a_olen
		)
{
#ifndef	_WIN32
	UTIL$LOGEV	l_ev;

	if ( UTIL$ATOMIC_LOAD(&s_ring.active) )
		{
		clock_gettime (CLOCK_REALTIME, &l_ev.ts);
		l_ev.tid = s_util$gettid ();
		l_ev.sev = STS$K_INFO;
		l_ev.cond = 0;
		l_ev.fac = "RAW";
		l_ev.pfxlen = 0;
		l_ev.ring = 1;

		s_ring$put (&l_ev, UTIL$K_LR_RAW, a_out, (unsigned) a_olen);
		return;
		}
#endif

	s_util$logwrite (g_logoutput, a_out, (size_t) a_olen);
}

/*
 * A record cut to fit the buffer gets a visible mark: " [BUFOVF]" ends the text in place of its last octets.
 * <a_olen> is the length the formatting asked for (it may be beyond <a_max>); returns the length of the record text.
 */
static int	s_util$cutmark (
		char *		a_out,
		int		a_olen,
		int		a_max
		)
{
static const char l_mark [] = " [BUFOVF]";

	if ( a_olen <= a_max )
		return	a_olen;

	memcpy (a_out + a_max - (int) (sizeof(l_mark) - 1), l_mark, sizeof(l_mark) - 1);

	return	a_max;
}



/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Turn the log ring on (TheWorks 50-3): from now on the records of $LOG/$LOG_FAO/$PUTMSG/$PUTMSG_FAO/$TRACE/$DUMPHEX/
**	__util$out() are formatted at the call into an in-process ring and written out by __util$logdrain()/__util$logflush()
**	(the loop of the program calls them) instead of a write() per record.  See utility_routines.h for the policy.
**
**  FORMAL PARAMETERS:
**
**	a_size	- the ring size, octets, UTIL$K_RINGMIN ... 2 GiB; 0 - UTIL$K_RINGDEF (1 MiB)
**	a_flags	- UTIL$M_LOGRING_SEQ (print the sequence number), UTIL$M_LOGRING_USEC (print microseconds), or 0
**	a_exitms - the time limit of the flush at the exit and after a FATAL record, ms; 0 - UTIL$K_EXITMS (2000)
**	a_waitms - the time limit an ERROR/FATAL record waits for room, ms; 0 - UTIL$K_WAITMS (1000)
**
**  IMPLICIT OUTPUTS:
**	The ring; pthread_atfork() and atexit() handlers, registered once per process.
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- the ring is on;
**	UTIL$S_INVARG	- <a_size> is out of range or <a_flags> has unknown bits;
**	UTIL$_LOGACTIVE	- the ring is on already;
**	UTIL$_LOGCLOSED	- a crash dump closed the ring before: it stays closed;
**	UTIL$_LOGNOTSUP	- no ring on this platform (Windows);
**	STS$K_ERROR	- no memory (errno), or the handlers could not be registered.
**--
*/
unsigned	__util$logring_init (
		size_t		a_size,
		unsigned	a_flags,
		unsigned	a_exitms,
		unsigned	a_waitms
		)
{
#ifdef	_WIN32
	(void) a_size; (void) a_flags; (void) a_exitms; (void) a_waitms;

	return	UTIL$_LOGNOTSUP;
#else
uint8_t	*l_buf;
char	*l_stg;
const char *l_env;
time_t	l_now;
struct tm l_tm;

	if ( !a_size )
		a_size = UTIL$K_RINGDEF;

	if ( (a_size < UTIL$K_RINGMIN) || ((uint64_t) a_size > UTIL$K_RINGMAX) || (a_flags & ~(UTIL$M_LOGRING_SEQ | UTIL$M_LOGRING_USEC)) )
		return	UTIL$S_INVARG;

	if ( UTIL$K_CR_CLOSED == __atomic_load_n (&s_crashing, __ATOMIC_SEQ_CST) )
		return	UTIL$_LOGCLOSED;			/* After a crash dump the ring stays closed	*/

	/* The arguments first; then STARLET_LOGRING=OFF (or 0, NO): the ring stays off, the log is synchronous - for a debugger	*/
	if ( (l_env = getenv ("STARLET_LOGRING")) && (!strcasecmp (l_env, "OFF") || !strcmp (l_env, "0") || !strcasecmp (l_env, "NO")) )
		return	UTIL$_LOGOFF;

	a_size &= ~(size_t) 7;

	if ( !(l_buf = malloc (a_size)) )
		return	STS$K_ERROR;

	if ( !(l_stg = malloc (UTIL$K_STGSZ)) )
		{
		free (l_buf);
		return	STS$K_ERROR;
		}

	s_ring$olock ();
	s_ring$lock ();

	if ( UTIL$ATOMIC_LOAD(&s_ring.active) )
		{
		s_ring$unlock ();
		s_ring$ounlock ();
		free (l_buf);
		free (l_stg);

		return	UTIL$_LOGACTIVE;
		}

	if ( !s_ring.atfork )
		{
		if ( pthread_atfork (s_ring$prefork, s_ring$postfork, s_ring$child) || atexit (s_ring$atexit) )
			{
			s_ring$unlock ();
			s_ring$ounlock ();
			free (l_buf);
			free (l_stg);

			return	STS$K_ERROR;
			}

		s_ring.atfork = 1;
		}

	if ( s_crash$install () )
		{
		s_ring$unlock ();
		s_ring$ounlock ();
		free (l_buf);
		free (l_stg);

		return	STS$K_ERROR;
		}

	l_now = time (NULL);
	localtime_r (&l_now, &l_tm);
	__atomic_store_n (&s_util$tzoff, (long) l_tm.tm_gmtoff, __ATOMIC_RELAXED);	/* For the time of LOGCRASH (no localtime_r() there)	*/

	s_ring$clear ();
	s_ring.buf = l_buf;
	s_ring.stg = l_stg;
	s_ring.size = a_size;
	s_ring.hyst = $MAX(a_size / 8, 2 * UTIL$K_RESERVE);
	s_ring.flags = a_flags;
	s_ring.exitms = a_exitms ? a_exitms : UTIL$K_EXITMS;
	s_ring.waitms = a_waitms ? a_waitms : UTIL$K_WAITMS;
	s_ring.wrok = 1;
	s_ring.endleft = 0;
	s_ring.donesq = s_ring.seq;			/* The sequence numbers are of the process: nothing of this ring is out yet	*/
	s_ring.pfxc.sec = (time_t) -1;
	s_ring.ipfxc.sec = (time_t) -1;
	memset (&s_ring.st, 0, sizeof(s_ring.st));
	__atomic_store_n (&s_ring.o_written, 0, __ATOMIC_RELAXED);
	__atomic_store_n (&s_ring.o_wroctets, 0, __ATOMIC_RELAXED);
	__atomic_store_n (&s_ring.o_partial, 0, __ATOMIC_RELAXED);
	__atomic_store_n (&s_ring.o_eagain, 0, __ATOMIC_RELAXED);
	__atomic_store_n (&s_ring.o_fail, 0, __ATOMIC_RELAXED);
	__atomic_store_n (&s_ring.o_failoct, 0, __ATOMIC_RELAXED);
	s_ring.fswitch = 0;

	UTIL$ATOMIC_STORE(&s_ring.active, 1);

	s_ring$unlock ();
	s_ring$ounlock ();

	return	STS$K_SUCCESS;
#endif
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Give the calling thread an alternate signal stack for the crash dump of the log ring, so a stack overflow in it is
**	written out too (the thread which called __util$logring_init() has one already).  A thread which has an alternate
**	stack (of the program, of a sanitizer) keeps it - the handler runs on that one.  The stack (64 KiB) is let go when the
**	thread ends.  May be called before or after __util$logring_init(), once per thread is enough.
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- the thread has an alternate stack;
**	STS$K_ERROR	- no memory, or sigaltstack() failed (errno);
**	UTIL$_LOGNOTSUP	- Windows.
**--
*/
#ifdef	_WIN32
/* No crash dump on Windows (no ring there) */
unsigned	__util$logcrash (
		int		a_sig
		)
{
	(void) a_sig;

	return	UTIL$_LOGNOTSUP;
}
#endif

unsigned	__util$logring_thread (void)
{
#ifdef	_WIN32
	return	UTIL$_LOGNOTSUP;
#else
	return	s_crash$altstack () ? STS$K_ERROR : STS$K_SUCCESS;
#endif
}

#ifndef	_WIN32
/*
 * __util$logring_end() after a crash dump (or during one): the dump is waited for (at most exitms + 200 ms, never freed under
 * it); the ring stays allocated - a thread which crashed may hold its locks - the handlers are taken off, the ring is off.
 */
static	unsigned	s_ring$endclosed (void)
{
int64_t	l_wend = s_ring$deadline (s_ring.exitms + UTIL$K_CRASHWAITMS);

	while ( (UTIL$K_CR_DUMP == __atomic_load_n (&s_crashing, __ATOMIC_SEQ_CST)) && s_ring$msleft (l_wend) )
		poll (NULL, 0, 1);

	if ( UTIL$K_CR_DUMP == __atomic_load_n (&s_crashing, __ATOMIC_SEQ_CST) )
		return	UTIL$_LOGTMO;

	s_crash$remove ();
	UTIL$ATOMIC_STORE(&s_ring.active, 0);

	return	UTIL$_LOGCLOSED;
}
#endif

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Turn the log ring off: flush it within <a_ms>, then the logging is synchronous again.  The records which did not go
**	out in time are counted as not written (errno ETIMEDOUT): the summary comes with the next record written.  A loss
**	record still pending is tried once more without blocking; if it does not go out, it is counted as not written too
**	(the records it reports stay in UTIL$LOGSTAT.lost, never in the failed writes).  A pipe or a terminal is held open by
**	a descriptor of the ring's own (Linux) until this call: call it before the log descriptor is closed when the reader
**	is to see the end of the file.
**
**  FORMAL PARAMETERS:
**
**	a_ms	- the time limit of the flush, ms; 0 - the exit limit of __util$logring_init()
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- all went out, or the ring was off;
**	UTIL$_LOGWRERR	- all is out or counted, but a part was counted as not written while it waited (a failed write);
**	UTIL$_LOGTMO	- the time ran out, records were counted as not written.
**--
*/
unsigned	__util$logring_end (
		unsigned	a_ms
		)
{
#ifdef	_WIN32
	(void) a_ms;

	return	STS$K_SUCCESS;
#else
int		l_done;
uint64_t	l_fail0;

	if ( !UTIL$ATOMIC_LOAD(&s_ring.active) )
		return	STS$K_SUCCESS;

	if ( s_ring$mine () )
		return	UTIL$_LOGTMO;				/* Not inside our own output	*/

	if ( s_ring$closed () )
		return	s_ring$endclosed ();

	l_fail0 = __atomic_load_n (&s_ring.o_fail, __ATOMIC_RELAXED);
	l_done = s_ring$wait (a_ms ? a_ms : s_ring.exitms);

	s_ring$olock ();

	/* Once more: records which came in after the wait may go out without waiting	*/
	if ( UTIL$ATOMIC_LOAD(&s_ring.active) && (UTIL$K_OUT_EMPTY != s_ring$out (0)) )
		l_done = 0;

	/* A write which failed in that last pass: not a clean success either	*/
	if ( (1 == l_done) && (__atomic_load_n (&s_ring.o_fail, __ATOMIC_RELAXED) != l_fail0) )
		l_done = 2;

	s_ring$lock ();

	if ( !UTIL$ATOMIC_LOAD(&s_ring.active) )
		{
		/* Switched off meanwhile (the exit handler): what it left over is counted - not a success	*/
		if ( !l_done && !s_ring.endleft )
			l_done = 1;
		if ( (1 == l_done) && (__atomic_load_n (&s_ring.o_fail, __ATOMIC_RELAXED) != l_fail0) )
			l_done = 2;			/* A write of the other ender failed while we waited	*/
		s_ring$unlock ();
		s_ring$ounlock ();

		return	(1 == l_done) ? STS$K_SUCCESS : (2 == l_done) ? UTIL$_LOGWRERR : UTIL$_LOGTMO;
		}

	/* From here no crash dump can start (it would read what is freed): s_crashing NONE -> ENDING.  A dump which started
	** first wins: the ring is then never freed (s_ring$endclosed)
	*/
	{
	long	l_st = UTIL$K_CR_NONE;

	if ( !__atomic_compare_exchange_n (&s_crashing, &l_st, UTIL$K_CR_ENDING, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST) )
		{
		s_ring$unlock ();
		s_ring$ounlock ();

		return	s_ring$endclosed ();
		}
	}

	if ( s_ring$leftovers () )
		l_done = 0;

	s_crash$remove ();				/* First: no crash dump of a ring which is let go	*/
	s_ring$clear ();
	__atomic_store_n (&s_crashing, UTIL$K_CR_NONE, __ATOMIC_SEQ_CST);

	s_ring$unlock ();
	s_ring$ounlock ();

	return	(1 == l_done) ? STS$K_SUCCESS : (2 == l_done) ? UTIL$_LOGWRERR : UTIL$_LOGTMO;
#endif
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Write out of the log ring what can go out now without blocking (the loop of the program calls it on every turn,
**	and when poll() says POLLOUT on the descriptor of __util$logfd()).  A partial write is resumed by the next call.
**	When another thread is writing the ring out at the moment, returns at once.  A no-op when the ring is off.
**
**  FORMAL PARAMETERS:
**
**	a_pending - receives the number of records still waiting (the ring, the output buffer, a pending loss
**		  record); may be NULL
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- done (also with records still waiting: see <a_pending>);
**	UTIL$_LOGCLOSED	- a crash dump closed the ring: nothing to drain, <a_pending> 0.
**--
*/
unsigned	__util$logdrain (
		unsigned	*a_pending
		)
{
#ifndef	_WIN32
	if ( UTIL$ATOMIC_LOAD(&s_ring.active) && s_ring$closed () )
		{
		if ( a_pending )
			*a_pending = 0;

		return	UTIL$_LOGCLOSED;			/* A crash dump closed the ring: nothing to drain	*/
		}

	if ( UTIL$ATOMIC_LOAD(&s_ring.active) && s_ring$otrylock () )
		{
		if ( UTIL$ATOMIC_LOAD(&s_ring.active) )
			s_ring$out (s_ring.hyst);		/* One pass, up to the end of the ring seen at its start	*/
		s_ring$ounlock ();
		}
#endif

	return	__util$logfd (NULL, a_pending);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Write the log ring out synchronously, waiting for the descriptor up to <a_ms>: before the program writes to the log
**	descriptor past the log routines, before it exits, after a burst it wants out now.  A no-op when the ring is off.
**
**  FORMAL PARAMETERS:
**
**	a_ms	- the time limit, ms; 0 - the exit limit of __util$logring_init()
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- all out (or the ring is off);
**	UTIL$_LOGWRERR	- done, but a part was counted as not written (a failed write, or left when the ring was switched off);
**	UTIL$_LOGTMO	- the time ran out, records are still waiting (or the caller's own output is under it);
**	UTIL$_LOGCLOSED	- a crash dump closed the ring: nothing to flush.
**--
*/
unsigned	__util$logflush (
		unsigned	a_ms
		)
{
#ifndef	_WIN32
	if ( UTIL$ATOMIC_LOAD(&s_ring.active) )
		{
		if ( s_ring$closed () )
			return	UTIL$_LOGCLOSED;		/* A crash dump closed the ring	*/

		if ( s_ring$mine () )
			return	UTIL$_LOGTMO;			/* Our own output under us: no wait for ourselves	*/

		switch ( s_ring$wait (a_ms ? a_ms : s_ring.exitms) )
			{
			case 1:	return	STS$K_SUCCESS;
			case 2:	return	UTIL$_LOGWRERR;		/* Out, but a part counted as not written (UTIL$LOGSTAT.ringfail)	*/
			default:return	UTIL$_LOGTMO;
			}
		}
#else
	(void) a_ms;
#endif
	return	STS$K_SUCCESS;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The log descriptor and whether anything waits to be written to it - for the poll() of the program's loop: with
**	<*a_pending> non-zero it asks POLLOUT on <*a_fd> and calls __util$logdrain() when it comes.
**
**  FORMAL PARAMETERS:
**
**	a_fd	  - receives the log descriptor; may be NULL
**	a_pending - receives the number of records waiting (0 with the ring off); may be NULL
**
**  RETURN VALUE:
**	STS$K_SUCCESS.
**--
*/
unsigned	__util$logfd (
		int		*a_fd,
		unsigned	*a_pending
		)
{
uint64_t	l_n = 0;

	if ( a_fd )
		*a_fd = g_logoutput;

#ifndef	_WIN32
	if ( a_pending && UTIL$ATOMIC_LOAD(&s_ring.active) )
		{
		s_ring$lock ();
		l_n = s_ring.nrec + (s_ring.loss.count ? 1 : 0);
		s_ring$unlock ();

		l_n += (uint64_t) __atomic_load_n (&s_ring.stgpend, __ATOMIC_RELAXED);
		}
#endif

	if ( a_pending )
		*a_pending = (unsigned) $MIN(l_n, (uint64_t) UINT_MAX);

	return	STS$K_SUCCESS;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The counters of the log output: the ring (see UTIL$LOGSTAT) and the write failures (counted with the ring off too).
**	Takes only the input lock of the ring, never waits for a write-out.  The counters of the ring are zeroed by
**	__util$logring_init() and kept after __util$logring_end(); with no output under way, exactly
**	accepted = written + ringfail + pending; the records lost are counted apart (lost).  wrfail* are of the process.
**
**  FORMAL PARAMETERS:
**
**	a_st	- receives the counters
**
**  RETURN VALUE:
**	STS$K_SUCCESS; UTIL$S_INVARG - <a_st> is NULL.
**--
*/
unsigned	__util$logstat (
		UTIL$LOGSTAT	*a_st
		)
{
#ifndef	_WIN32
int	l_closed;
#endif

	if ( !a_st )
		return	UTIL$S_INVARG;

	memset (a_st, 0, sizeof(*a_st));

#ifndef	_WIN32
	l_closed = s_ring$closed ();

	if ( !l_closed )				/* After a dump the counters are frozen - and a crashed thread may hold the lock	*/
		s_ring$lock ();

	*a_st = s_ring.st;
	a_st->seq = s_ring.seq;
	a_st->active = (unsigned) UTIL$ATOMIC_LOAD(&s_ring.active);
	a_st->flags = s_ring.flags;
	a_st->size = s_ring.size;
	a_st->used = s_ring.head - s_ring.tail;
	a_st->pending = s_ring.nrec;
	a_st->losspend = s_ring.loss.count;
	a_st->closed = (unsigned) l_closed;
	a_st->dumped = __atomic_load_n (&s_ring.dumped, __ATOMIC_RELAXED);
	a_st->dumpoctets = __atomic_load_n (&s_ring.dumpoctets, __ATOMIC_RELAXED);

	if ( !l_closed )
		s_ring$unlock ();

	a_st->pending += (uint64_t) __atomic_load_n (&s_ring.stgpend, __ATOMIC_RELAXED);
	a_st->written = __atomic_load_n (&s_ring.o_written, __ATOMIC_RELAXED);
	a_st->wroctets = __atomic_load_n (&s_ring.o_wroctets, __ATOMIC_RELAXED);
	a_st->partial = __atomic_load_n (&s_ring.o_partial, __ATOMIC_RELAXED);
	a_st->eagain = __atomic_load_n (&s_ring.o_eagain, __ATOMIC_RELAXED);
	a_st->ringfail = __atomic_load_n (&s_ring.o_fail, __ATOMIC_RELAXED);
	a_st->ringfailoctets = __atomic_load_n (&s_ring.o_failoct, __ATOMIC_RELAXED);
#endif

	s_util$wflock ();
	a_st->wrfail = s_wftot_recs;
	a_st->wrfailoctets = s_wftot_octets;
	a_st->wrsums = s_wftot_sums;
	a_st->wrfailpend = s_wfail.recs;
	s_util$wfunlock ();

	return	STS$K_SUCCESS;
}



unsigned	__util$putmsg
			(
		unsigned	sts,
			...
			)

{
va_list arglist;
char	out[UTIL$SZ_OUTBUF + 8];
int	olen, sev;
EMSG_RECORD *msgrec;
UTIL$LOGEV l_ev;

	/*
	** Out to buffer "DD-MM-YYYY HH:MM:SS.msec <PID/TID> " prefix
	*/
	olen = s_util$logbegin (out, &l_ev, $SEV(sts), sts, NULL);	/* "DD-MM-YYYY HH:MM:SS.msc <tid> ", or its room */

	if ( 1 & __util$getmsg(sts, &msgrec) )				/* Retrieve the message record */
		{
		va_start (arglist, sts);				/* Format text message */
		olen += vsnprintf(out + olen, UTIL$SZ_OUTBUF - olen, msgrec->text, arglist);
		va_end (arglist);
		}
	else	{							/* Format text message with the default FAO */
		sev = $SEV(sts);
		olen += snprintf(out + olen, UTIL$SZ_OUTBUF - olen, s_defmsgfao, s_severity[sev], sts,
			$FAC(sts), $FAC(sts), sev, sev, (unsigned) $MSG(sts), (int) $MSG(sts));
		}

	/* (v)snprintf() returns the length it WOULD have written - clamp before appending, a cut record is marked */
	olen = s_util$cutmark(out, olen, UTIL$SZ_OUTBUF - 1);

	/* Add <LF> at end of record*/
	out[olen++] = '\n';

	/* Write to file and flush buffer depending on severity level */
	s_util$logsink (out, olen, &l_ev);

	/* ARL - for android logcat */
	#ifdef ANDROID_LOGCAT
		__android_log_print(ANDROID_LOG_VERBOSE, " --- ", "%.*s", olen, out);
	#endif

	return	sts;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Format a catalogue message by code, with the call-site module, function
**	and line and any arguments, and write it to the log. Descriptor form
**	behind __util$putmsg().
**
**  FORMAL PARAMETERS:
**
**	sts	Condition/message code
**	__mod	Call-site module name
**	__fi	Call-site function name
**	__li	Call-site line number
**	...	Message arguments
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Reads the message catalogue; writes to the log destination.
**
**  RETURN VALUE:
**	The <sts> argument.
**--
*/
unsigned	__util$putmsgd
			(
		unsigned	sts,
		const char *	__mod,
		const char *	__fi,
		unsigned	__li,
			...
			)

{
va_list arglist;
const char	lfmt [] = {"[%s:%u] "},
	mfmt [] = {"[%s\\%s:%u] "};
char	out[UTIL$SZ_OUTBUF + 8];
int	olen, sev;
EMSG_RECORD *msgrec;
UTIL$LOGEV l_ev;

	/*
	** Out to buffer "DD-MM-YYYY HH:MM:SS.msec <PID/TID> " prefix
	*/
	olen = s_util$logbegin (out, &l_ev, $SEV(sts), sts, NULL);	/* "DD-MM-YYYY HH:MM:SS.msc <tid> ", or its room */
	olen += __mod
		? snprintf (out + olen, UTIL$SZ_OUTBUF - olen, mfmt, __mod, __fi, __li)
		: snprintf (out + olen, UTIL$SZ_OUTBUF - olen, lfmt, __fi, __li);

	olen = $MIN(UTIL$SZ_OUTBUF - 1, olen);

	if ( 1 & __util$getmsg(sts, &msgrec) )				/* Retrieve the message record */
		{
		va_start (arglist, __li);				/* Format text message */
		olen += vsnprintf(out + olen, UTIL$SZ_OUTBUF - olen, msgrec->text, arglist);
		va_end (arglist);
		}
	else	{							/* Format text message with the default FAO */
		sev = $SEV(sts);
		olen += snprintf(out + olen, UTIL$SZ_OUTBUF - olen, s_defmsgfao, s_severity[sev], sts,
			$FAC(sts), $FAC(sts), (int) sev, (int) sev, (unsigned) $MSG(sts), (int) $MSG(sts));
		}


	olen = s_util$cutmark(out, olen, UTIL$SZ_OUTBUF - 1);	/* A cut record is marked */

	/* Add <LF> at end of record*/
	out[olen++] = '\n';

	/* Write to file and flush buffer depending on severity level */
	s_util$logsink (out, olen, &l_ev);

	/* ARL - for android logcat */
	#ifdef ANDROID_LOGCAT
		__android_log_print(ANDROID_LOG_VERBOSE, __mod, "%.*s", olen, out);
	#endif

	return	sts;
}




/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The FAO variant of __util$putmsg(): look the catalogue record up by its
**	condition value and format its text as an FAO control string (via
**	__util$faol()) rather than a printf format, then write it to the log
**	destination with the usual timestamp/PID prefix. The record text may
**	use the FAO directives (!UL, !UQ, !AS, !AD, !XL ...); each variadic
**	parameter must be passed already cast to fao_prm_t.
**
**  FORMAL PARAMETERS:
**
**	sts	Condition/message code selecting the catalogue record
**	...	FAO parameters for the record text, each cast to fao_prm_t
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Reads the message catalogue; writes to the log destination.
**
**  RETURN VALUE:
**	sts
**--
*/
unsigned	__util$putmsg_fao	(unsigned sts, int prmcnt, ...)
{
va_list	arglist;
char	out [UTIL$SZ_OUTBUF + 8];
fao_desc_t	bodydsc = {0};
unsigned short	bodylen = 0;
int	olen, sev, n, l_fas;
fao_prm_t	prm [16];
EMSG_RECORD *msgrec;
UTIL$LOGEV l_ev;

	olen = s_util$logbegin (out, &l_ev, $SEV(sts), sts, NULL);	/* "DD-MM-YYYY HH:MM:SS.msc <tid> ", or its room */

	olen = $MIN(UTIL$SZ_OUTBUF - 1, olen);

	/*
	**  Collect the FAO parameters into a list for __util$faol().  The
	**  count is taken from the caller rather than assumed: reading more
	**  arguments than were passed is undefined behaviour, and telling
	**  __util$faol() there are sixteen of them defeats its own guard
	**  against a control string with more directives than parameters -
	**  a mismatch between a catalogue entry and its caller would then
	**  format whatever the stack happened to hold.
	*/
	if ( prmcnt > (int) (sizeof(prm)/sizeof(prm[0])) )
		prmcnt = (int) (sizeof(prm)/sizeof(prm[0]));

	if ( prmcnt < 0 )
		prmcnt = 0;

	va_start (arglist, prmcnt);
	for ( n = 0; n < prmcnt; n++ )
		prm[n] = va_arg(arglist, fao_prm_t);
	va_end (arglist);

	if ( 1 & __util$getmsg(sts, &msgrec) )				/* Format the record text through FAO */
		{
		/*  Prefix the caller's severity - %<S>- - so one record can show its INFO/WARNING/... face.
		**  A record that carries a real VMS mnemonic (from its own $XXX_MSGENT table, trimmed by
		**  __util$inimsg()) gets it glued on as %FAC-S-MNEMONIC, ; one that never set the field
		**  (a caller-built EMSG_RECORD, e.g. a test harness's own table) keeps the plain %FAC-S-
		**  envelope this had before the field existed, body glued straight on - see V.01-28's
		**  facname precedent: a trailing field left NULL by an old initializer changes nothing.
		*/
		sev = $SEV(sts);
		olen += (msgrec->mnemonic && *msgrec->mnemonic)
			? snprintf(out + olen, UTIL$SZ_OUTBUF - olen, "%%%s-%c-%s, ",
				(msgrec->facname && *msgrec->facname) ? msgrec->facname : "NONAME", s_severity[sev], msgrec->mnemonic)
			: snprintf(out + olen, UTIL$SZ_OUTBUF - olen, "%%%s-%c-",
				(msgrec->facname && *msgrec->facname) ? msgrec->facname : "NONAME", s_severity[sev]);
		olen = $MIN(olen, UTIL$SZ_OUTBUF - 1);

		/* FAO right after the envelope, in <out> itself: what does not fit is cut by FAO and marked BUFOVF (TheWorks 50-3) */
		bodydsc.dsc$w_length = (unsigned short) (UTIL$SZ_OUTBUF - olen - 1);
		bodydsc.dsc$a_pointer = out + olen;
		l_fas = __util$faol (msgrec->text, &bodylen, &bodydsc, prm, n);
		olen += (int) bodylen;
		olen = s_util$faomark (out, olen, l_fas);
		}
	else	{							/* No record - the default diagnostic */
		sev = $SEV(sts);
		olen += snprintf(out + olen, UTIL$SZ_OUTBUF - olen, s_defmsgfao, s_severity[sev], sts,
			$FAC(sts), $FAC(sts), (int) sev, (int) sev, (unsigned) $MSG(sts), (int) $MSG(sts));
		}

	olen = $MIN(UTIL$SZ_OUTBUF - 1, olen);
	out[olen++] = '\n';

	s_util$logsink (out, olen, &l_ev);

	return	sts;
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The FAO variant of __util$putmsgd(): as __util$putmsg_fao(), but with the
**	module/function/line location prefix used by the debug $PUTMSG_FAO macro.
**
**  FORMAL PARAMETERS:
**
**	sts		Condition/message code selecting the catalogue record
**	__mod,__fi,__li	Module, function and line of the call site
**	...		FAO parameters for the record text, each cast to fao_prm_t
**
**  RETURN VALUE:
**	sts
**--
*/
unsigned	__util$putmsgd_fao	(unsigned sts, const char *__mod, const char *__fi, unsigned __li, int prmcnt, ...)
{
va_list	arglist;
const char	lfmt [] = {"[%s:%u] "},
	mfmt [] = {"[%s\\%s:%u] "};
char	out [UTIL$SZ_OUTBUF + 8];
fao_desc_t	bodydsc = {0};
unsigned short	bodylen = 0;
int	olen, sev, n, l_fas;
fao_prm_t	prm [16];
EMSG_RECORD *msgrec;
UTIL$LOGEV l_ev;

	olen = s_util$logbegin (out, &l_ev, $SEV(sts), sts, NULL);	/* "DD-MM-YYYY HH:MM:SS.msc <tid> ", or its room */
	olen += __mod
		? snprintf (out + olen, UTIL$SZ_OUTBUF - olen, mfmt, __mod, __fi, __li)
		: snprintf (out + olen, UTIL$SZ_OUTBUF - olen, lfmt, __fi, __li);

	olen = $MIN(UTIL$SZ_OUTBUF - 1, olen);

	/*  The count is the caller's, see __util$putmsg_fao() above  */
	if ( prmcnt > (int) (sizeof(prm)/sizeof(prm[0])) )
		prmcnt = (int) (sizeof(prm)/sizeof(prm[0]));

	if ( prmcnt < 0 )
		prmcnt = 0;

	va_start (arglist, prmcnt);
	for ( n = 0; n < prmcnt; n++ )
		prm[n] = va_arg(arglist, fao_prm_t);
	va_end (arglist);

	if ( 1 & __util$getmsg(sts, &msgrec) )
		{
		/*  Prefix the caller's severity - %<S>- - as __util$putmsg_fao() does, mnemonic and all;
		**  see its own comment for the NULL-mnemonic fallback that keeps an old caller-built
		**  EMSG_RECORD (never set the field) on the plain %FAC-S- envelope.
		*/
		sev = $SEV(sts);
		olen += (msgrec->mnemonic && *msgrec->mnemonic)
			? snprintf(out + olen, UTIL$SZ_OUTBUF - olen, "%%%s-%c-%s, ",
				(msgrec->facname && *msgrec->facname) ? msgrec->facname : "NONAME", s_severity[sev], msgrec->mnemonic)
			: snprintf(out + olen, UTIL$SZ_OUTBUF - olen, "%%%s-%c-",
				(msgrec->facname && *msgrec->facname) ? msgrec->facname : "NONAME", s_severity[sev]);
		olen = $MIN(olen, UTIL$SZ_OUTBUF - 1);

		/* FAO right after the envelope, in <out> itself: what does not fit is cut by FAO and marked BUFOVF (TheWorks 50-3) */
		bodydsc.dsc$w_length = (unsigned short) (UTIL$SZ_OUTBUF - olen - 1);
		bodydsc.dsc$a_pointer = out + olen;
		l_fas = __util$faol (msgrec->text, &bodylen, &bodydsc, prm, n);
		olen += (int) bodylen;
		olen = s_util$faomark (out, olen, l_fas);
		}
	else	{
		sev = $SEV(sts);
		olen += snprintf(out + olen, UTIL$SZ_OUTBUF - olen, s_defmsgfao, s_severity[sev], sts,
			$FAC(sts), $FAC(sts), (int) sev, (int) sev, (unsigned) $MSG(sts), (int) $MSG(sts));
		}

	olen = $MIN(UTIL$SZ_OUTBUF - 1, olen);
	out[olen++] = '\n';

	s_util$logsink (out, olen, &l_ev);

	return	sts;
}






/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Format a record under a printf-style format and write it, with the
**	timestamp / severity / location prefix, to the current log destination.
**	This is the routine the $LOG macro expands to in a debug build.  With
**	STS$M_SYSLOG in <sev> the record goes to the syslog service as well,
**	exactly as __util$log() does it.  The location is "[module\function:line]",
**	or "[function:line]" when the module name is NULL.
**
**  FORMAL PARAMETERS:
**
**	fac	Facility name for the prefix
**	sev	Record severity (STS$K_*)
**	fmt	printf-style format string
**	__mod	Call-site module name
**	__func	Call-site function name
**	__line	Call-site line number
**	...	Format arguments
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Writes to the current log destination (and the SYSLOG socket, if set).
**
**  RETURN VALUE:
**	The severity logged (STS$K_WARN ... STS$K_FATAL, STS$K_UNDEF for a value beyond), with
**	STS$M_SYSLOG masked off, so the call may be used in a return statement.
**--
*/
unsigned	__util$logd
			(
		const char *	fac,
		unsigned	sev,
		const char *	fmt,
		const char *	__mod,
		const char *	__func,
		unsigned	__line,
			...
			)

{
va_list arglist;
const char	__fmt [] = {"[%s\\%s:%u] %%%s-%c:  "},
	l_lfmt [] = {"[%s:%u] %%%s-%c:  "};
char	out[UTIL$SZ_OUTBUF + 8];
unsigned olen, l_sev = s_util$sev (sev), l_opcom = sev & STS$M_SYSLOG;
UTIL$LOGEV l_ev;


	/*
	** Out to buffer "DD-MM-YYYY HH:MM:SS.msec [<function>\<line>]-E-:" prefix;
	** with no module name it is "[<function>:<line>]" as $trace() and $putmsgd() print it
	*/
	olen = s_util$logbegin (out, &l_ev, l_sev, 0, fac);	/* "DD-MM-YYYY HH:MM:SS.msc <tid> ", or its room */
	olen += __mod
		? snprintf (out + olen, UTIL$SZ_OUTBUF - olen, __fmt, __mod, __func, __line, fac, s_severity[l_sev])
		: snprintf (out + olen, UTIL$SZ_OUTBUF - olen, l_lfmt, __func, __line, fac, s_severity[l_sev]);
	olen = $MIN(olen, UTIL$SZ_OUTBUF - 1);

	va_start (arglist, __line);
	olen += vsnprintf(out + olen, UTIL$SZ_OUTBUF - olen, fmt, arglist);
	va_end (arglist);

	olen = (unsigned) s_util$cutmark(out, (int) $MIN(olen, (unsigned) INT_MAX), UTIL$SZ_OUTBUF - 1);	/* A cut record is marked */

	/* Add <LF> at end of record*/
	out[olen++] = '\n';

	/* Write to file and flush buffer depending on severity level */
	s_util$logsink (out, (int) olen, &l_ev);

		/* ARL - for android logcat */
	#ifdef ANDROID_LOGCAT
		__android_log_print(ANDROID_LOG_VERBOSE, fac, "%.*s", olen, out);
	#endif


#ifndef	_WIN32
	if ( l_opcom )						/* As __util$log() does in the release build	*/
		{
		va_start (arglist, __line);
		olen = vsnprintf(out, UTIL$SZ_OUTBUF, fmt, arglist);
		va_end (arglist);

		syslog((l_sev & 1) ? LOG_INFO : LOG_ERR, "%.*s", olen, out);
		}
#else
	(void) l_opcom;
#endif

	return	s_util$sevrc(l_sev);
}









/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The FAO twin of __util$logd(): as __util$log_fao(), but with the
**	call-site [module\function:line] descriptor used by the debug
**	$LOG_FAO macro.
**
**  FORMAL PARAMETERS:
**
**	a_fac	Facility name for the envelope
**	a_sev	Record severity (STS$K_*)
**	a_ctl	FAO control string
**	a_mod	Call-site module name
**	a_func	Call-site function name
**	a_line	Call-site line number
**	a_prmcnt	Number of FAO parameters that follow (0..16)
**	...	FAO parameters, each already cast to fao_prm_t
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Writes to the current log destination.
**
**  RETURN VALUE:
**	The severity, as __util$logd() returns it.
**--
*/
unsigned	__util$logd_fao (
		const char	*a_fac,
		unsigned	a_sev,
		const char	*a_ctl,
		const char	*a_mod,
		const char	*a_func,
		unsigned	a_line,
		int	a_prmcnt,
			...
		)
{
va_list	l_arglist;
const char l_fmt [] = "[%s\\%s:%u] %%%s-%c:  ", l_lfmt [] = "[%s:%u] %%%s-%c:  ";
char	l_out [UTIL$SZ_OUTBUF + 8], *l_body;
fao_desc_t	l_bodydsc = {0};
unsigned short	l_bodylen = 0;
unsigned l_olen, l_isev = s_util$sev (a_sev), l_opcom = a_sev & STS$M_SYSLOG;
int	l_n, l_fas;
fao_prm_t	l_prm [16];
UTIL$LOGEV l_ev;

	/* "DD-MM-YYYY HH:MM:SS.msc <tid> " + [mod\func:line] (or [func:line] with no module) + %<fac>-<s>: */
	l_olen = (unsigned) s_util$logbegin (l_out, &l_ev, l_isev, 0, a_fac);
	l_olen += a_mod
		? snprintf (l_out + l_olen, UTIL$SZ_OUTBUF - l_olen, l_fmt, a_mod, a_func, a_line, a_fac, s_severity[l_isev])
		: snprintf (l_out + l_olen, UTIL$SZ_OUTBUF - l_olen, l_lfmt, a_func, a_line, a_fac, s_severity[l_isev]);
	l_olen = $MIN(l_olen, UTIL$SZ_OUTBUF - 1);

	/* The FAO parameters: the count is the caller's, see __util$putmsg_fao() */
	if ( a_prmcnt > (int) (sizeof(l_prm)/sizeof(l_prm[0])) )
		a_prmcnt = (int) (sizeof(l_prm)/sizeof(l_prm[0]));

	if ( a_prmcnt < 0 )
		a_prmcnt = 0;

	va_start (l_arglist, a_prmcnt);
	for ( l_n = 0; l_n < a_prmcnt; l_n++ )
		l_prm[l_n] = va_arg(l_arglist, fao_prm_t);
	va_end (l_arglist);

	/* FAO right after the envelope, in <l_out> itself: what does not fit is cut by FAO and marked BUFOVF */
	l_bodydsc.dsc$w_length = (unsigned short) (UTIL$SZ_OUTBUF - l_olen - 1);
	l_bodydsc.dsc$a_pointer = l_body = l_out + l_olen;

	l_fas = __util$faol (a_ctl, &l_bodylen, &l_bodydsc, l_prm, l_n);
	l_olen += l_bodylen;

	l_olen = (unsigned) s_util$faomark (l_out, (int) l_olen, l_fas);
	l_bodylen = (unsigned short) ((l_olen > (unsigned) (l_body - l_out)) ? l_olen - (unsigned) (l_body - l_out) : 0);	/* SYSLOG: the body	*/
											/* as it is in the record, the marker too	*/
	l_out[l_olen++] = '\n';

	s_util$logsink (l_out, (int) l_olen, &l_ev);

	/* ARL - for android logcat */
	#ifdef ANDROID_LOGCAT
		__android_log_print(ANDROID_LOG_VERBOSE, a_mod, "%.*s", l_olen, l_out);
	#endif

#ifndef	_WIN32
	if ( l_opcom )		/* The body is formatted already - reuse it	*/
		syslog((l_isev & 1) ? LOG_INFO : LOG_ERR, "%.*s", (int) l_bodylen, l_body);
#else
	(void) l_opcom;
#endif

	return	s_util$sevrc(l_isev);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Format a record in RFC-3164 form and send it as a UDP datagram to the SYSLOG host set by __util$deflog(); a no-op,
**	STS$K_SUCCESS, with no host.  The socket is created once by the first call with a host, thread-safe.  Writes no message
**	(the logging may be what called it) and never terminates the process.
**
**  FORMAL PARAMETERS:
**
**	fac	Syslog facility code
**	sev	Syslog severity code
**	tag	Message tag (program/facility name)
**	msg	Message text
**	msglen	Length of <msg> in octets
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Sends a datagram on the module-static SYSLOG socket.
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- sent, or there is no host to send to;
**	STS$K_ERROR	- the socket could not be created or the datagram not sent.
**--
*/

/*
 * The syslog socket: 0 - not created yet, 1 - one thread is creating it, 2 - ready. A thread which finds
 * the state 1 yields until it changes; a failed creation puts 0 back, the next call tries again.
 */
static long	s_sysl_state;
static int	s_sysl_sd = -1;

static int	s_util$syslog_open (void)
{
	for ( ;; )
		{
		if ( 2 == UTIL$ATOMIC_LOAD(&s_sysl_state) )
			return	0;

		if ( UTIL$ATOMIC_CAS(&s_sysl_state, 0, 1) )
			break;

		UTIL$ATOMIC_YIELD();
		}

#ifdef	_WIN32
		{
		WSADATA l_wsa;

		if ( WSAStartup(MAKEWORD(2,2), &l_wsa) )
			{
			UTIL$ATOMIC_STORE(&s_sysl_state, 0);
			return	-1;
			}
		}
#endif

	if ( 0 > (s_sysl_sd = (int) socket(AF_INET, SOCK_DGRAM, 0)) )
		{
		UTIL$ATOMIC_STORE(&s_sysl_state, 0);
		return	-1;
		}

	UTIL$ATOMIC_STORE(&s_sysl_state, 2);

	return	0;
}

unsigned	__util$syslog
		(
		int		fac,
		int		sev,
		const char *	tag,
		const char *	msg,
		int		msglen
		)
{
char	buf[128];
int	l_n;

#ifdef	_WIN32

WSAMSG msg_desc = { 0 };
WSABUF   bufv[] = {{0, buf, }, {0, (char *) msg}};

#else
struct	iovec bufv[] = {{buf, 0}, {(void *) msg, 0}};
struct	msghdr  msg_desc = {0};
#endif

	/* No host - nothing to send, and nothing wrong with that */
	if ( AF_INET != slogsock.sin_family )
		return	STS$K_SUCCESS;

	if ( !msg || (msglen < 0) )
		msglen = 0;

	if ( !tag )
		tag = "";

	if ( s_util$syslog_open () )
		return	STS$K_ERROR;

	/* Form <priority + severity> part, add the tag field; snprintf() says what it WOULD have written */
#ifdef	_WIN32
	l_n = snprintf(buf, sizeof(buf), "<%d> %s: ", fac  + sev, tag);
	bufv[0].len = (ULONG) $MIN(l_n, (int) sizeof(buf) - 1);
	bufv[1].len = (ULONG) msglen;

	msg_desc.name = (LPSOCKADDR) &slogsock;
	msg_desc.namelen = sizeof(slogsock);

	msg_desc.lpBuffers = (void *) &bufv;
	msg_desc.dwBufferCount = sizeof(bufv)/sizeof(bufv[0]);

	if ( 0 >  WSASendMsg (s_sysl_sd, &msg_desc, 0, 0, 0, 0) )
		return	STS$K_ERROR;
#else
	l_n = snprintf(buf, sizeof(buf), "<%d> %16s: ", fac  + sev, tag);
	bufv[0].iov_len = (size_t) $MIN(l_n, (int) sizeof(buf) - 1);
	bufv[1].iov_len = (size_t) msglen;

	msg_desc.msg_name = &slogsock;
	msg_desc.msg_namelen = sizeof(slogsock);

	msg_desc.msg_iov = (void *) &bufv;
	msg_desc.msg_iovlen = sizeof(bufv)/sizeof(bufv[0]);

	if ( 0 >  sendmsg (s_sysl_sd, &msg_desc, 0) )
		return	STS$K_ERROR;
#endif

	return	STS$K_SUCCESS;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Write the current value of every descriptor in an option table to the
**	log destination. Password descriptors (OPTS$K_PWD) are shown masked.
**	An integer option is shown by its size (1, 2, 4 or 8 octets, 0 - int).
**
**  FORMAL PARAMETERS:
**
**	a_opts	Option table: address of an OPTS array terminated by OPTS_NULL
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Writes to the current log destination.
**
**  RETURN VALUE:
**	STS$K_SUCCESS.
**--
*/
int	__util$showparams	(
			const OPTS *	a_opts
			)
{
const OPTS	*l_opt;
const ASC	*l_asc;
unsigned long long	l_u64;
unsigned	l_u32, l_nlen;
unsigned short	l_u16;
unsigned char	l_u8;
const char	*l_name;

	for (l_opt = a_opts; l_opt->name.len; l_opt++)
		{
		l_nlen = l_opt->name.len;
		l_name = l_opt->name.sts;
		l_asc = (const ASC *) l_opt->ptr;

		switch ( l_opt->type )
			{
			case	OPTS$K_PORT:
				memcpy(&l_u16, l_opt->ptr, sizeof(l_u16));
				$LOG_FAO(STS$K_INFO, "!AD = !UW (0x!XW)", l_nlen, l_name, l_u16, l_u16);
				break;

			case	OPTS$K_IP4:
				$LOG_FAO(STS$K_INFO, "!AD = !AZ", l_nlen, l_name, inet_ntoa( *((struct in_addr *) l_opt->ptr)) );
				break;

			case	OPTS$K_OPT:
				$LOG_FAO(STS$K_INFO, "!AD = !AZ", l_nlen, l_name, * ((int *) l_opt->ptr) ? "ON" : "OFF");
				break;

			 case	OPTS$K_INT:
				switch ( l_opt->sz )
					{
					case (sizeof (unsigned long long)):
						memcpy(&l_u64, l_opt->ptr, sizeof(l_u64));
						$LOG_FAO(STS$K_INFO, "!AD = !UQ (0x!XQ)", l_nlen, l_name, l_u64, l_u64);
						break;

					case (sizeof (unsigned char)):
						memcpy(&l_u8, l_opt->ptr, sizeof(l_u8));
						$LOG_FAO(STS$K_INFO, "!AD = !UB (0x!XB)", l_nlen, l_name, l_u8, l_u8);
						break;

					case (sizeof (unsigned short)):
						memcpy(&l_u16, l_opt->ptr, sizeof(l_u16));
						$LOG_FAO(STS$K_INFO, "!AD = !UW (0x!XW)", l_nlen, l_name, l_u16, l_u16);
						break;

					default:
						memcpy(&l_u32, l_opt->ptr, sizeof(l_u32));
						$LOG_FAO(STS$K_INFO, "!AD = !SL (0x!XL)", l_nlen, l_name, l_u32, l_u32);
						break;
					}
				break;

			case	OPTS$K_STR:
				$LOG_FAO(STS$K_INFO, "!AD[0:!UL] ='!AD'", l_nlen, l_name, (unsigned) l_asc->len, (unsigned) l_asc->len, l_asc->sts);
				break;

			case	OPTS$K_PWD:
				$LOG_FAO(STS$K_INFO, "!AD[0:!UL] ='<password>'", l_nlen, l_name, (unsigned) l_asc->len);
				break;

			}
		}

	return	STS$K_SUCCESS;
}


#define	UTIL$SZ_OPTVAL	4096						/* The largest value of an option, octets	*/

/* Compare two texts of <a_len> octets ignoring the case; zero if the same */
static	inline int	s_util$ncasecmp (
	const char *	a_s1,
	const char *	a_s2,
	size_t		a_len
		)
{
#ifdef	_WIN32
	return	_strnicmp (a_s1, a_s2, a_len);
#else
	return	strncasecmp (a_s1, a_s2, a_len);
#endif
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Look an option up in an OPTS table by the name typed on the command line or
**	in a configuration file.  The case does not matter.  A name spelled out in
**	full wins; otherwise the text must be the leading part of exactly one option
**	name (the DCL rule, as __util$lookup_key() with UTIL$K_LOOKUP_ABBREV).
**
**  FORMAL PARAMETERS:
**
**	a_opts		Option table terminated by OPTS_NULL
**	a_name		The text typed (not NUL-terminated)
**	a_namelen	Its length
**	a_found		Receives the table entry, on STS$K_SUCCESS
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- found;
**	STS$K_WARN	- an abbreviation which fits several options (ambiguous);
**	STS$K_ERROR	- no such option (or an empty name).
**--
*/
static	int	s_util$optfind (
	const OPTS *	a_opts,
	const char *	a_name,
	size_t		a_namelen,
	const OPTS **	a_found
		)
{
const OPTS	*l_opt, *l_hit = NULL;
int	l_ambig = 0;

	if ( !a_namelen )
		return	STS$K_ERROR;

	for ( l_opt = a_opts; l_opt->name.len; l_opt++ )
		{
		/* Longer than the option name can not be an abbreviation of it ("NSERVERXYZ" is not "NSERVER") */
		if ( a_namelen > l_opt->name.len )
			continue;

		if ( s_util$ncasecmp (a_name, l_opt->name.sts, a_namelen) )
			continue;

		if ( a_namelen == l_opt->name.len )		/* Spelled out in full - this one, whatever else it abbreviates */
			{
			*a_found = l_opt;
			return	STS$K_SUCCESS;
			}

		if ( l_hit )
			l_ambig = 1;
		else	l_hit = l_opt;
		}

	if ( !l_hit )
		return	STS$K_ERROR;

	*a_found = l_hit;

	return	l_ambig ? STS$K_WARN : STS$K_SUCCESS;
}

/* Accumulate the status of a run over many options: error beats warning beats info beats plain success */
static	inline int	s_util$stsmerge (
		int	a_cur,
		int	a_new
		)
{
	if ( 1 & a_new )
		return	((STS$K_INFO == a_new) && (STS$K_SUCCESS == a_cur)) ? STS$K_INFO : a_cur;

	if ( STS$K_WARN == a_new )
		return	(1 & a_cur) ? STS$K_WARN : a_cur;

	return	STS$K_ERROR;
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Convert the text of a value according to the type of an option and store it in the variable of the option.
**	White space around the text is dropped from a copy, then one pair of matching quotes (" or ') around the whole value.
**	OPTS$K_INT: decimal, 0x.. or 0.. number, exactly <sz> octets are stored: 1, 2, 8 unsigned (no minus sign, 0...2^n-1),
**	4 and 0 (int) signed (int32 range); a number which does not fit or trailing text is a bad value; OPTS$K_PORT: 0...65535,
**	host byte order; OPTS$K_IP4: dotted-decimal, struct in_addr; OPTS$K_OPT: int set to 1; OPTS$K_STR/PWD: an ASC cut at
**	min(<sz>, ASC$K_SZ - 1); OPTS$K_CONF: file name, read at once, not allowed in a configuration file.
**
**  FORMAL PARAMETERS:
**
**	a_opts		The whole table (OPTS$K_CONF reads the file against it)
**	a_opt		The option
**	a_val		The text of the value
**	a_ctx		Where the text came from - "arg 3" or "file :12" - for the messages
**	a_inconf	Non-zero if it comes from a configuration file
**
**  RETURN VALUE:
**	STS$K_SUCCESS; STS$K_ERROR for a bad value, an unsupported size or a type unknown;
**	for OPTS$K_CONF the status of __util$readconfig().
**--
*/
static	int	s_util$optset (
	const OPTS *	a_opts,
	const OPTS *	a_opt,
	const char *	a_val,
	const char *	a_ctx,
		int	a_inconf
		)
{
char	l_val [UTIL$SZ_OPTVAL], *l_end = NULL;
const char	*l_b, *l_e, *l_name = a_opt->name.sts;
size_t	l_len, l_sz;
unsigned long long	l_ull = 0;
long long	l_sll;
unsigned	l_u32, l_nlen = a_opt->name.len;
unsigned short	l_u16;
unsigned char	l_u8;
int	l_ok = 1;
ASC	*l_asc = (ASC *) a_opt->ptr;

	/* The value without the white space around it, in a buffer of our own */
	for ( l_b = a_val; isspace ((unsigned char) *l_b); l_b++ )
		;

	l_e = l_b + strlen (l_b);
	while ( (l_e > l_b) && isspace ((unsigned char) l_e[-1]) )
		l_e--;

	if ( (l_len = (size_t) (l_e - l_b)) >= sizeof(l_val) )
		{
		$LOG_FAO(STS$K_ERROR, "!AZ : The value of the option !AD is too long", a_ctx, l_nlen, l_name);
		return	STS$K_ERROR;
		}

	memcpy (l_val, l_b, l_len);
	l_val[l_len] = '\0';

	/* A value in matching quotes ("a b" or 'a b') loses them; a lone or unbalanced quote stays as it is */
	if ( (l_len >= 2) && (('"' == l_val[0]) || ('\'' == l_val[0])) && (l_val[0] == l_val[l_len - 1]) )
		{
		memmove (l_val, l_val + 1, l_len - 2);
		l_val[l_len -= 2] = '\0';
		}

	switch ( a_opt->type )
		{
		case	OPTS$K_CONF:
			if ( a_inconf )
				{
				$LOG_FAO(STS$K_ERROR, "!AZ : The option !AD names a configuration file and is not allowed in one, skip", a_ctx, l_nlen, l_name);
				return	STS$K_ERROR;
				}

			if ( l_asc )				/* Store the name of the configuration file	*/
				{
				l_asc->len = (unsigned char) strnlen (l_val, ASC$K_SZ - 1);
				memcpy (l_asc->sts, l_val, l_asc->len);
				l_asc->sts[l_asc->len] = '\0';
				}

			return	__util$readconfig (l_val, (OPTS *) a_opts);

		case	OPTS$K_PORT:
			errno = 0;
			l_ull = strtoull (l_val, &l_end, 0);
			l_ok = !errno && (l_end != l_val) && !*l_end && (l_ull <= 0xFFFF);

			l_u16 = (unsigned short) l_ull;
			if ( l_ok )
				memcpy (a_opt->ptr, &l_u16, sizeof(l_u16));
			break;

		case	OPTS$K_IP4:
#ifdef	_WIN32
			l_ok = (1 == inet_pton (AF_INET, l_val, a_opt->ptr));
#else
			l_ok = inet_aton (l_val, (struct in_addr *) a_opt->ptr);
#endif
			break;

		case	OPTS$K_OPT:
			* ((int *) a_opt->ptr) = 1;
			break;

		case	OPTS$K_INT:
			l_sz = a_opt->sz ? a_opt->sz : sizeof(int);

			if ( (1 != l_sz) && (2 != l_sz) && (4 != l_sz) && (8 != l_sz) )
				{
				$LOG_FAO(STS$K_ERROR, "!AZ : The option !AD has the unsupported size !UL", a_ctx, l_nlen, l_name, (unsigned) l_sz);
				return	STS$K_ERROR;
				}

			errno = 0;
			if ( (4 == l_sz) )				/* Signed: -2147483648...2147483647 */
				{
				l_sll = strtoll (l_val, &l_end, 0);
				l_ok = !errno && (l_end != l_val) && !*l_end && (l_sll >= INT32_MIN) && (l_sll <= INT32_MAX);
				l_ull = (unsigned long long) l_sll;
				}
			else	{					/* 1, 2, 8 octets: unsigned, no minus sign, 0...2^n-1 */
				l_ull = strtoull (l_val, &l_end, 0);
				l_ok = ('-' != l_val[0]) && !errno && (l_end != l_val) && !*l_end && ((8 == l_sz) || (l_ull < (1ULL << (8 * l_sz))));
				}

			if ( !l_ok )
				break;

			switch ( l_sz )				/* Exactly <sz> octets, whatever the variable is aligned to */
				{
				case 1:
					l_u8 = (unsigned char) l_ull;
					memcpy (a_opt->ptr, &l_u8, sizeof(l_u8));
					break;

				case 2:
					l_u16 = (unsigned short) l_ull;
					memcpy (a_opt->ptr, &l_u16, sizeof(l_u16));
					break;

				case 4:
					l_u32 = (unsigned) l_ull;
					memcpy (a_opt->ptr, &l_u32, sizeof(l_u32));
					break;

				default:
					memcpy (a_opt->ptr, &l_ull, sizeof(l_ull));
					break;
				}
			break;

		case	OPTS$K_PWD:
		case	OPTS$K_STR:
			l_sz = a_opt->sz ? a_opt->sz : ASC$K_SZ;

			/* The ASC holds ASC$K_SZ octets, the last one is for the NUL */
			l_asc->len = (unsigned char) strnlen (l_val, (l_sz < (ASC$K_SZ - 1)) ? l_sz : (ASC$K_SZ - 1));
			memcpy (l_asc->sts, l_val, l_asc->len);
			l_asc->sts[l_asc->len] = '\0';
			break;

		default:
			$LOG_FAO(STS$K_ERROR, "!AZ : Unrecognized option's !AD internal type : 0x!XL", a_ctx, l_nlen, l_name, (unsigned) a_opt->type);
			return	STS$K_ERROR;
		}

	if ( !l_ok )
		{
		if ( OPTS$K_IP4 == a_opt->type )
			$LOG_FAO(STS$K_ERROR, "!AZ : Error conversion '!AZ' to IP4 address", a_ctx, l_val);
		else	$LOG_FAO(STS$K_ERROR, "!AZ : Bad value '!AZ' of the option !AD", a_ctx, l_val, l_nlen, l_name);

		return	STS$K_ERROR;
		}

	return	STS$K_SUCCESS;
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Read one line of a configuration file, octet by octet, so that its length is known
**	whatever it holds.  The line feed is not stored.  Up to <a_bufsz> - 1 octets are kept, as
**	fgets() kept them; a line of <a_bufsz> - 1 octets or more is flagged long (with fgets() a
**	line of <a_bufsz> - 2 octets still fitted with its LF) and the rest of it is read and
**	dropped.  A last line without a line feed is a line.
**
**  FORMAL PARAMETERS:
**
**	a_finp	The stream
**	a_buf	Receives the line, NUL-terminated
**	a_bufsz	The size of <a_buf>, at least 2
**	a_len	Receives the number of octets kept in <a_buf>
**	a_flags	Receives UTIL$M_CFG_LONG (<a_bufsz> - 1 octets or more), UTIL$M_CFG_NUL
**		(a NUL octet among the octets kept)
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- a line is in <a_buf>;
**	STS$K_WARN	- the end of the file, nothing was read;
**	STS$K_ERROR	- a read error (ferror()); errno is the one of the failed read, the
**			  octets of the line read so far are not to be used.
**--
*/
enum	{
	UTIL$M_CFG_LONG	= 1,
	UTIL$M_CFG_NUL	= 2
};

static	int	s_util$cfgline	(
		FILE *	a_finp,
		char *	a_buf,
		int	a_bufsz,
		int *	a_len,
		int *	a_flags
			)
{
int	l_c = EOF, l_len = 0, l_flags = 0, l_any = 0;

	while ( EOF != (l_c = getc(a_finp)) )
		{
		l_any = 1;

		if ( '\n' == l_c )
			break;

		if ( l_len < (a_bufsz - 1) )
			{
			if ( !l_c )
				l_flags |= UTIL$M_CFG_NUL;

			a_buf[l_len++] = (char) l_c;
			}

		if ( l_len == (a_bufsz - 1) )
			l_flags |= UTIL$M_CFG_LONG;
		}

	a_buf[l_len] = '\0';
	*a_len = l_len;
	*a_flags = l_flags;

	if ( (EOF == l_c) && ferror(a_finp) )
		return	STS$K_ERROR;

	return	l_any ? STS$K_SUCCESS : STS$K_WARN;
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Fill a table of typed option descriptors from a text configuration
**	file. Each line has the form -name=value (or /name=value); text after a '!'
**	is a comment, unless the '!' is inside "..." or '...'.  The name may be
**	abbreviated to a unique prefix and a name spelled out in full wins.
**	The same OPTS table may be shared with __util$getparams().  OPTS$K_CONF
**	is rejected here with a message: a configuration file does not name another.
**
**  FORMAL PARAMETERS:
**
**	a_fconf	Zero-terminated path of the configuration file
**	a_opts	OPTS table terminated by OPTS_NULL
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Reads the named file; updates the variables named by the descriptors.
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- all the lines were taken;
**	STS$K_INFO	- an option is unknown: it is skipped and logged as a warning, the
**			  file may serve several programs (the low bit is set: not a failure);
**	STS$K_ERROR	- a bad file name, an unreadable file, a bad value, a line which does
**			  not begin with '-' or '/', an ambiguous abbreviation, OPTS$K_CONF, a line
**			  longer than 254 octets (unless the rest of it is a comment), a line with a
**			  NUL octet before its comment.  Every one of them is logged, the rest of the
**			  file is still processed.  A read error of the file is logged too and ends
**			  the reading: STS$K_ERROR, whatever the lines read before it gave.
**--
*/
int	__util$readconfig	(
		const	char *	a_fconf,
			OPTS *	a_opts
			)
{
int	l_i, l_sts = STS$K_SUCCESS, l_rc, l_flags, l_len, l_cut, l_errno;
FILE	*l_finp;
char	*l_argp, *l_valp, l_buf[256], l_ctx [320];
size_t	l_namelen;
const OPTS	*l_opt = NULL;

	/*
	 * Is the configuration file has been specified ?
	 */
	if ( !a_fconf || !(*a_fconf) || !a_opts )
		return	$LOG_FAO(STS$K_ERROR, "No configuration file is provided, check input");

	if ( !(l_finp = fopen(a_fconf, "r")) )
		return	$LOG_FAO(STS$K_ERROR, "Error open file '!AZ', errno = !SL", a_fconf, errno);

	/*
	* We expect to see opts in form: -<options_name>=<options_value>
	*/
	for ( l_i = 1; ; l_i++ )
		{
		/* The next line; the rest of a line longer than the buffer is dropped, not read as a line of its own */
		if ( !(1 & (l_rc = s_util$cfgline(l_finp, l_buf, (int) sizeof(l_buf), &l_len, &l_flags))) )
			{
			if ( STS$K_WARN == l_rc )			/* The end of the file */
				break;

			/* A read error is not the end of the file: what has been read is a part of it */
			l_errno = errno;
			fclose(l_finp);

			return	$LOG_FAO(STS$K_ERROR, "!AZ :!SL : Error reading the file, errno = !SL, the rest of it is not read", a_fconf, l_i, l_errno);
			}

		if ( !(l_cut = __util$uncomment(l_buf, l_len, '!')) )
			continue;

		/* No comment marker in what has been read: a value cut short must not be taken as the value */
		if ( (UTIL$M_CFG_LONG & l_flags) && (l_cut == l_len) )
			{
			$LOG_FAO(STS$K_ERROR, "!AZ :!SL : The line is longer than !UL octets, skip", a_fconf, l_i, (unsigned) (sizeof(l_buf) - 2));
			l_sts = STS$K_ERROR;
			continue;
			}

		/* A NUL octet would end the line where it stands: what follows it would be lost unseen */
		if ( (UTIL$M_CFG_NUL & l_flags) && memchr(l_buf, '\0', (size_t) l_cut) )
			{
			$LOG_FAO(STS$K_ERROR, "!AZ :!SL : The line holds a NUL octet, skip", a_fconf, l_i);
			l_sts = STS$K_ERROR;
			continue;
			}

		if ( !__util$trim(l_buf, (int) strlen(l_buf)) )
			continue;

		snprintf (l_ctx, sizeof(l_ctx), "%s :%d", a_fconf, l_i);

		if ( (*(l_argp = l_buf) != '-') && (*l_argp != '/') )
			{
			$LOG_FAO(STS$K_ERROR, "!AZ : Option must be started with a '-' or '/', skip : '!AZ'", l_ctx, l_buf);
			l_sts = STS$K_ERROR;
			continue;
			}

		l_argp++;

		if ( (l_valp = strchr(l_argp, '=')) )
			{
			l_namelen = (size_t) (l_valp - l_argp);
			l_valp++;
			}
		else	{
			l_namelen = strlen(l_argp);
			l_valp = l_argp + l_namelen;			/* An empty value	*/
			}

		while ( l_namelen && isspace ((unsigned char) l_argp[l_namelen - 1]) )
			l_namelen--;

		/*
		* Compare a given option name against options list, we expect that options list
		* is terminated by zero-length entry.  A name in full wins, else a unique abbreviation.
		*/
		l_rc = s_util$optfind (a_opts, l_argp, l_namelen, &l_opt);

		if ( !(1 & l_rc) )
			{
			if ( STS$K_WARN == l_rc )
				$LOG_FAO(STS$K_ERROR, "!AZ : Ambiguous abbreviation '!AD' of an option, skip", l_ctx, (unsigned) l_namelen, l_argp);
			else	$LOG_FAO(STS$K_WARN, "!AZ : Skip unrecognized or unused option '!AD'", l_ctx, (unsigned) l_namelen, l_argp);

			l_sts = s_util$stsmerge (l_sts, (STS$K_WARN == l_rc) ? STS$K_ERROR : STS$K_INFO);
			continue;
			}

		l_sts = s_util$stsmerge (l_sts, s_util$optset (a_opts, l_opt, l_valp, l_ctx, 1));
		}

	fclose(l_finp);

	return	l_sts;
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Parse the program argument vector against a table of typed option
**	descriptors. Accepts -name=value, /name=value and --name=value; the name
**	is case-insensitive and may be abbreviated to a unique prefix, a name spelled
**	out in full wins.  An OPTS$K_CONF option triggers an immediate read of the
**	named file via __util$readconfig().  The argument vector is never modified.
**
**  FORMAL PARAMETERS:
**
**	a_argc	Argument count, as passed to main()
**	a_argv	Argument vector
**	a_opts	OPTS table terminated by OPTS_NULL
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Updates the variables named by the descriptors.
**
**  RETURN VALUE:
**	STS$K_SUCCESS	- every argument was taken;
**	STS$K_ERROR	- a bad value, an unknown or ambiguous option, an argument which does
**			  not begin with '-' or '/', an error reading the configuration file.
**			  Each one is logged and the rest of the arguments is still processed;
**	STS$K_INFO	- only the configuration file named by OPTS$K_CONF had unknown options
**			  (skipped and logged; the low bit is set).
**--
*/
int	__util$getparams	(
			int	a_argc,
			char *	a_argv[],
		const OPTS *	a_opts
			)
{
int	l_i, l_sts = STS$K_SUCCESS, l_rc;
size_t	l_namelen;
const char	*l_argp, *l_valp;
const OPTS	*l_opt = NULL;
char	l_ctx [32];

	/*
	* We expect to see opts in form:
	*	-<options_name>=<options_value>
	*  or
	*	/<options_name>=<options_value>
	*/
	for ( l_i = 1; l_i < a_argc; l_i++ )
		{
		/* Skip zero length strings	*/
		if ( !a_argv[l_i] || !*a_argv[l_i] )
			continue;

		snprintf (l_ctx, sizeof(l_ctx), "arg %d", l_i);

		/* Check option designator	*/
		if ( (*(l_argp = a_argv[l_i]) != '-') && (*l_argp != '/') )
			{
			$LOG_FAO(STS$K_ERROR, "!AZ : Option must be started with '-' or '/', skip : '!AZ'", l_ctx, a_argv[l_i]);
			l_sts = STS$K_ERROR;
			continue;
			}

		if ( *(l_argp + 1) == '-' )
			l_argp++;

		l_argp++;

		if ( (l_valp = strchr(l_argp, '=')) )
			{
			l_namelen = (size_t) (l_valp - l_argp);
			l_valp++;
			}
		else	{
			l_namelen = strlen(l_argp);
			l_valp = l_argp + l_namelen;			/* An empty value	*/
			}

		/*
		* Compare a given from command line option name against options list,
		* we expect that options list is terminated by zero-length entry.
		* A name in full wins, else a unique abbreviation.
		*/
		l_rc = s_util$optfind (a_opts, l_argp, l_namelen, &l_opt);

		if ( !(1 & l_rc) )
			{
			if ( STS$K_WARN == l_rc )
				$LOG_FAO(STS$K_ERROR, "!AZ : Ambiguous abbreviation '!AD' of an option, skip", l_ctx, (unsigned) l_namelen, l_argp);
			else	$LOG_FAO(STS$K_ERROR, "!AZ : Skip unrecognized option: '!AD'", l_ctx, (unsigned) l_namelen, l_argp);

			l_sts = STS$K_ERROR;
			continue;
			}

		l_sts = s_util$stsmerge (l_sts, s_util$optset (a_opts, l_opt, l_valp, l_ctx, 0));
		}

	return	l_sts;
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Write a formatted hexadecimal/ASCII dump of a memory region to the log
**	destination, laid out sixteen octets per line as 'offset: hex ... ascii'.
**	Normally invoked through the $DUMPHEX macro, which supplies the call site.
**
**  FORMAL PARAMETERS:
**
**	a__fi	Call-site function name (from $DUMPHEX)
**	a__li	Call-site line number (from $DUMPHEX)
**	a_src	Address of the region to dump
**	a_srclen	Number of octets to dump
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Writes to the current log destination.
**
**  RETURN VALUE:
**	NONE.
**--
*/

void	__util$dumphex	(
		const char *	a__fi,
		unsigned	a__li,
		const void *	a_src,
		unsigned short	a_srclen
			)
{
const char	l_fmt [] = {"[%s:%u] Dump of %u octets follows:"};
#define		UTILS$SZ_HEXWIDTH	80
char	l_out[256];
unsigned char *l_src = (unsigned char *) a_src, l_low, l_high;
unsigned l_olen = 0, i, j;
UTIL$LOGEV l_ev;

	/*
	** Out to buffer "DD-MM-YYYY HH:MM:SS.msec [<function>\<line>]" prefix
	*/
	l_olen = (unsigned) s_util$logbegin (l_out, &l_ev, STS$K_INFO, 0, "DUMP");	/* "DD-MM-YYYY HH:MM:SS.msc <tid> ", or its room */
	l_olen += snprintf (l_out + l_olen, sizeof(l_out) - 1 - l_olen, l_fmt, a__fi, a__li, a_srclen);


	/* Add <LF> at end of record*/
	l_olen = $MIN(sizeof(l_out) - 1, l_olen);
	l_out[l_olen++] = '\n';

	s_util$logsink (l_out, (int) l_olen, &l_ev);

	memset(l_out, ' ', UTILS$SZ_HEXWIDTH);

	/*
	** Format variable part of string line
	*/
	for (i = 0; i < ((a_srclen / 16));  i++)
		{
		l_olen = snprintf(l_out, UTILS$SZ_HEXWIDTH, "\t+%04x:  ", i * 16);
		l_olen = $MIN(UTILS$SZ_HEXWIDTH - 1, l_olen);

		memset(l_out + l_olen, ' ', UTILS$SZ_HEXWIDTH - l_olen);

		for (j = 0; j < 16; j++, l_src++)
			{
			l_high = (*l_src) >> 4;
			l_low = (*l_src) & 0x0f;

			l_out[l_olen + j * 3] = l_high + ((l_high < 10) ? '0' : 'a' - 10);
			l_out[l_olen + j * 3 + 1] = l_low + ((l_low < 10) ? '0' : 'a' - 10);

			l_out[l_olen + 16*3 + 2 + j] = isprint(*l_src) ? *l_src : '.';
			}

		/* Add <LF> at end of record*/
		l_out[UTILS$SZ_HEXWIDTH - 1] = '\n';

		/* Write to file and flush buffer depending on severity level */
		s_util$lograw (l_out, UTILS$SZ_HEXWIDTH);
		}

	if ( a_srclen % 16 )
		{
		l_olen = snprintf(l_out, UTILS$SZ_HEXWIDTH, "\t+%04x:  ", i * 16);
		l_olen = $MIN(UTILS$SZ_HEXWIDTH - 1, l_olen);

		memset(l_out + l_olen, ' ', UTILS$SZ_HEXWIDTH - l_olen);

		for (j = 0; j < a_srclen % 16; j++, l_src++)
			{
			l_high = (*l_src) >> 4;
			l_low = (*l_src) & 0x0f;

			l_out[l_olen + j * 3] = l_high + ((l_high < 10) ? '0' : 'a' - 10);
			l_out[l_olen + j * 3 + 1] = l_low + ((l_low < 10) ? '0' : 'a' - 10);

			l_out[l_olen + 16*3 + 2 + j] = isprint(*l_src) ? *l_src : '.';
			}

		/* Add <LF> at end of record*/
		l_out[UTILS$SZ_HEXWIDTH - 1] = '\n';

		/* Write to file and flush buffer depending on severity level */
		s_util$lograw (l_out, UTILS$SZ_HEXWIDTH);
		}
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Format up to sixteen octets as a single hex-and-ASCII dump line of the
**	form 'XX XX ... XX  ....ascii....'. Unused columns are space-padded and
**	non-printable octets are shown as a dot. Does not read past <a_src>.
**
**  FORMAL PARAMETERS:
**
**	a_src	Address of the octets to format
**	a_srclen	Number of octets; values above 16 are clamped to 16
**	a_out	Destination buffer
**	a_outsz	Size of <a_out>; must be at least 67 bytes or the routine returns 0
**	a_outlen	Receives the number of bytes written; optional, may be NULL
**
**  IMPLICIT INPUTS/OUTPUTS:
**	NONE.
**
**  RETURN VALUE:
**	Number of bytes written; 0 indicates <a_outsz> was too small or <a_out> is NULL.
**--
*/
int	__util$faohex	(
	const void *	a_src,
	unsigned short	a_srclen,
		char *	a_out,
	unsigned short	a_outsz,
	unsigned short	*a_outlen
			)
{
unsigned char *l_src = (unsigned char *) a_src, l_low, l_high;
unsigned l_j;

	if ( a_outlen )						/* optional */
		*a_outlen = 0;

	/* Required room: 16*3 (hex) + 2 (gap) + 16 (ascii) + 1 (NUL) = 67 octets */
	if ( !a_out || (a_outsz < (16*3 + 2 + 16 + 1)) || (!a_src && a_srclen) )
		return	0;

	memset(a_out, ' ', a_outsz);
	a_srclen = $MIN(16, a_srclen);

	/* Iterate only over the actually supplied octets - do not read past <a_src> */
	for (l_j = 0; l_j < a_srclen; l_j++, l_src++)
		{
		l_high = (*l_src) >> 4;
		l_low = (*l_src) & 0x0f;

		a_out[l_j * 3] = l_high + ((l_high < 10) ? '0' : 'a' - 10);
		a_out[l_j * 3 + 1] = l_low + ((l_low < 10) ? '0' : 'a' - 10);

		a_out[16*3 + 2 + l_j] = isprint(*l_src) ? *l_src : '.';
		}

	a_out[16*3 + 2 + 16] = '\0';

	if ( a_outlen )
		*a_outlen = (16*3 + 2 + 16);

	return	(16*3 + 2 + 16);
}









/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Emit a diagnostic trace record carrying the call-site module, function
**	and line. Reached through the $TRACE macro (and $IFTRACE, which guards
**	the record on a condition). Compiles to nothing under -DNDEBUG.
**
**  FORMAL PARAMETERS:
**
**	cond	Emit the record only when non-zero (from $IFTRACE)
**	fmt	A format string
**	__mod	Module name string
**	__fi	Function name string
**	__li	Line number in the source file
**	...	Format string arguments
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Writes to the current log destination.
**
**  RETURN VALUE:
**	NONE.
**--
*/
static const	char spaces[64 + 1] = {"                                                                "};	/* + 1: the NUL of the literal (GCC 15 -Wunterminated-string-initialization)	*/

void	__util$trace	(
			int	cond,
		const char *	fmt,
		const char *	__mod,
		const char *	__fi,
		unsigned	__li,
			...
			)
{
va_list arglist;

const char	lfmt [] = {"[%s:%u] "},
	mfmt [] = {"[%s\\%s:%u] "};
char	out[1024];
int	olen, len;
UTIL$LOGEV l_ev;

	if ( !cond )
		return;


	/*
	** Out to buffer "DD-MM-YYYY HH:MM:SS.msec [<function>\<line>]" prefix
	*/
	olen = s_util$logbegin (out, &l_ev, STS$K_INFO, 0, "TRACE");	/* "DD-MM-YYYY HH:MM:SS.msc <tid> ", or its room */
	olen += __mod
		? snprintf (out + olen, sizeof(out) - olen, mfmt, __mod, __fi, __li)
		: snprintf (out + olen, sizeof(out) - olen, lfmt, __fi, __li);

	if ( 0 < (len = (72 - olen)) )
		{
		memcpy(out + olen, spaces, len);
		olen += len;
		}

	/*
	** Format variable part of string line
	*/
	va_start (arglist, __li);
	olen += vsnprintf(out + olen, sizeof(out) - olen, fmt, arglist);
	va_end (arglist);

	olen = s_util$cutmark(out, olen, (int) sizeof(out) - 1);	/* A cut record is marked */

	/* Add <LF> at end of record*/
	out[olen++] = '\n';

	/* Write to file and flush buffer */
	s_util$logsink (out, olen, &l_ev);



	/* ARL - for android logcat */
	#ifdef ANDROID_LOGCAT
		__android_log_print(ANDROID_LOG_VERBOSE, __mod, "%.*s", olen, out);
	#endif


}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Like __util$logd() but without an explicit call-site descriptor: format
**	a record and write it to the current log destination.
**
**  FORMAL PARAMETERS:
**
**	fac	Facility name
**	sev	Record severity
**	fmt	printf-style format string
**	...	Format arguments
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Writes to the current log destination.
**
**  RETURN VALUE:
**	The severity logged: STS$K_WARN ... STS$K_FATAL, STS$K_UNDEF for a value beyond; the
**	STS$M_SYSLOG flag is not part of it.  The low bit is that of the severity.
**--
*/
unsigned	__util$log
			(
		const char *	fac,
		unsigned	sev,
		const char *	fmt,
			...
			)

{
va_list arglist;
const char lfmt [] = "%%%s-%C: ";
char	out[UTIL$SZ_OUTBUF + 8];
unsigned olen, l_sev = s_util$sev (sev), opcom = sev & STS$M_SYSLOG;
UTIL$LOGEV l_ev;

	/*
	** Out to buffer "DD-MM-YYYY HH:MM:SS.msec <tid> %<FAC>-E: " prefix; the severity is clamped
	** after STS$M_SYSLOG is gone, see s_util$sev()
	*/
	olen = s_util$logbegin (out, &l_ev, l_sev, 0, fac);	/* "DD-MM-YYYY HH:MM:SS.msc <tid> ", or its room */
	olen += snprintf (out + olen, UTIL$SZ_OUTBUF - olen, lfmt, fac, s_severity[l_sev]);
	olen = $MIN(olen, UTIL$SZ_OUTBUF - 1);

	va_start (arglist, fmt);
	olen += vsnprintf(out + olen, UTIL$SZ_OUTBUF - olen, fmt, arglist);
	va_end (arglist);

	olen = (unsigned) s_util$cutmark(out, (int) $MIN(olen, (unsigned) INT_MAX), UTIL$SZ_OUTBUF - 1);	/* Not sizeof(out): the padding is uninitialized; a cut record is marked */

	/* Add <LF> at end of record*/
	out[olen++] = '\n';

	/* Write to file and flush buffer depending on severity level */
	s_util$logsink (out, (int) olen, &l_ev);

	/* ARL - for android logcat */
	#ifdef ANDROID_LOGCAT
		__android_log_print(ANDROID_LOG_VERBOSE, fac, "%.*s", olen, out);
	#endif


#ifndef	_WIN32
	if ( opcom )
		{
		va_start (arglist, fmt);
		olen = vsnprintf(out, UTIL$SZ_OUTBUF, fmt, arglist);
		va_end (arglist);

		syslog((l_sev & 1) ? LOG_INFO : LOG_ERR, "%.*s", olen, out);
		}
#else
	(void) opcom;
#endif

	return	s_util$sevrc(l_sev);
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The FAO twin of __util$log(): format a record under an FAO control
**	string (via __util$faol(), so !UL/!UQ/!AZ/!AS/!XL/!%I/... are at hand)
**	and write it, with the usual timestamp / %<fac>-<S>: envelope, to the
**	current log destination. Reached through the $LOG_FAO macro, which
**	casts every parameter to fao_prm_t and derives the count for the
**	caller - exactly the $PUTMSG_FAO ergonomics.
**
**  FORMAL PARAMETERS:
**
**	a_fac	Facility name for the envelope
**	a_sev	Record severity (STS$K_*, optionally | STS$M_SYSLOG)
**	a_ctl	FAO control string
**	a_prmcnt	Number of FAO parameters that follow (0..16)
**	...	FAO parameters, each already cast to fao_prm_t
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Writes to the current log destination (and syslog on STS$M_SYSLOG).
**
**  RETURN VALUE:
**	The severity, as __util$log() returns it.
**--
*/
unsigned	__util$log_fao (
		const char	*a_fac,
		unsigned	a_sev,
		const char	*a_ctl,
		int	a_prmcnt,
			...
		)
{
va_list	l_arglist;
const char l_fmt [] = "%%%s-%C: ";
char	l_out [UTIL$SZ_OUTBUF + 8], *l_body;
fao_desc_t	l_bodydsc = {0};
unsigned short	l_bodylen = 0;
unsigned l_olen, l_isev = s_util$sev (a_sev), l_opcom = a_sev & STS$M_SYSLOG;
int	l_n, l_fas;
fao_prm_t	l_prm [16];
UTIL$LOGEV l_ev;

	/* The same sanity clamp as __util$log() applies, after STS$M_SYSLOG is gone	*/

	/* "DD-MM-YYYY HH:MM:SS.msc <tid> " + the %<fac>-<S>: envelope	*/
	l_olen = (unsigned) s_util$logbegin (l_out, &l_ev, l_isev, 0, a_fac);
	l_olen += snprintf (l_out + l_olen, UTIL$SZ_OUTBUF - l_olen, l_fmt, a_fac, s_severity[l_isev]);
	l_olen = $MIN(l_olen, UTIL$SZ_OUTBUF - 1);

	/* The FAO parameters: the count is the caller's, see __util$putmsg_fao() */
	if ( a_prmcnt > (int) (sizeof(l_prm)/sizeof(l_prm[0])) )
		a_prmcnt = (int) (sizeof(l_prm)/sizeof(l_prm[0]));

	if ( a_prmcnt < 0 )
		a_prmcnt = 0;

	va_start (l_arglist, a_prmcnt);
	for ( l_n = 0; l_n < a_prmcnt; l_n++ )
		l_prm[l_n] = va_arg(l_arglist, fao_prm_t);
	va_end (l_arglist);

	/* FAO right after the envelope, in <l_out> itself: what does not fit is cut by FAO and marked BUFOVF */
	l_bodydsc.dsc$w_length = (unsigned short) (UTIL$SZ_OUTBUF - l_olen - 1);
	l_bodydsc.dsc$a_pointer = l_body = l_out + l_olen;

	l_fas = __util$faol (a_ctl, &l_bodylen, &l_bodydsc, l_prm, l_n);
	l_olen += l_bodylen;

	l_olen = (unsigned) s_util$faomark (l_out, (int) l_olen, l_fas);
	l_bodylen = (unsigned short) ((l_olen > (unsigned) (l_body - l_out)) ? l_olen - (unsigned) (l_body - l_out) : 0);	/* SYSLOG: the body	*/
											/* as it is in the record, the marker too	*/
	l_out[l_olen++] = '\n';

	s_util$logsink (l_out, (int) l_olen, &l_ev);

	/* ARL - for android logcat */
	#ifdef ANDROID_LOGCAT
		__android_log_print(ANDROID_LOG_VERBOSE, a_fac, "%.*s", l_olen, l_out);
	#endif

#ifndef	_WIN32
	if ( l_opcom )		/* The body is formatted already - reuse it	*/
		syslog((l_isev & 1) ? LOG_INFO : LOG_ERR, "%.*s", (int) l_bodylen, l_body);
#else
	(void) l_opcom;
#endif

	return	s_util$sevrc(l_isev);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Format a log record exactly as $LOG would, but deliver it into a caller-
**	supplied buffer instead of the log destination - handy when the text is
**	needed as a string (a protocol field, a UI element, and so on).
**
**  FORMAL PARAMETERS:
**
**	out	Address of the output buffer
**	outsz	Size of <out> in bytes
**	outlen	Receives the number of bytes written
**	fac	Facility name
**	sev	Record severity
**	fmt	printf-style format string
**	...	Format arguments
**
**  IMPLICIT INPUTS/OUTPUTS:
**	NONE.
**
**  RETURN VALUE:
**	The severity logged, as __util$log() returns it (STS$M_SYSLOG is not part of it).
**--
*/
unsigned	__util$log2buf
			(
		void	*	out,
		int		outsz,
		int	*	outlen,
		const char *	fac,
		unsigned	sev,
		const char *	fmt,
			...
			)

{
va_list arglist;
const char lfmt [] = "%%%s-%C:";
char	*__outbuf = (char *) out;
unsigned	l_sev = s_util$sev (sev);
char	l_pfx [48];
int	l_pl;

	/*
	** Out to buffer "DD-MM-YYYY HH:MM:SS.msec [<function>\<line>]<FAC>-E:" prefix
	*/
	l_pl = s_util$prefix (l_pfx);			/* "DD-MM-YYYY HH:MM:SS.msc <tid> " */

	if ( outsz < 1 )				/* no usable room in the caller buffer	*/
		{
		*outlen = 0;
		return	s_util$sevrc(l_sev);
		}

	*outlen = $MIN(l_pl, outsz - 1);		/* the prefix, clamped to the caller buffer */
	memcpy (__outbuf, l_pfx, (size_t) *outlen);
	*outlen += snprintf (__outbuf + *outlen, outsz - *outlen, lfmt, fac, s_severity[l_sev]);

	/* snprintf() returns the length it WOULD have written; clamp before reusing
	** it as an offset, so the append below never gets a negative (huge) size when
	** the prefix alone already fills the buffer.
	*/
	*outlen = $MIN(*outlen, outsz - 1);

	va_start (arglist, fmt);
	*outlen += vsnprintf(__outbuf + *outlen, outsz - *outlen, fmt, arglist);
	va_end (arglist);

	/* outsz-1, not outsz: the explicit terminator below writes __outbuf[*outlen],
	** so *outlen == outsz would land one byte past the caller's buffer.
	*/
	*outlen = $MIN(*outlen, outsz - 1);

	/* Add NIL at end of record*/
	__outbuf[*outlen] = '\0';

	return	s_util$sevrc(l_sev);
}

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Redirect subsequent log output to a file and, optionally, remember the IPv4
**	address of a SYSLOG host (UDP port 514) for __util$syslog().  Nothing is sent
**	to that host automatically: neither a plain record nor STS$M_SYSLOG does it
**	(STS$M_SYSLOG goes to the local syslog(3)); the caller sends a record with
**	__util$syslog().  Called once at start-up, before the first $LOG.
**
**  FORMAL PARAMETERS:
**
**	logfile	Zero-terminated log file path to append to, or NULL for stdout
**	sloghost	Zero-terminated IPv4 address of a SYSLOG server, or NULL
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Sets the global g_logoutput descriptor and the SYSLOG host address used by __util$syslog().
**
**  RETURN VALUE:
**	STS$K_SUCCESS on success; the file could not be opened otherwise.
**--
*/
#ifdef	_WIN32
/*
 * s_logopen - the log file for appending. Windows: opened with FILE_SHARE_DELETE, so that
 * __util$rotatelogfile() can rename it (and anybody remove it) while it is open, as on POSIX -
 * open() of the C RTL does not share delete, and the rename was refused. GENERIC_WRITE, not
 * FILE_APPEND_DATA: keep = 0 truncates it; _O_APPEND puts every record at the end.
 */
static int	s_logopen	(
		const char *	a_path
			)
{
HANDLE	l_h;
int	l_fd;

	if ( INVALID_HANDLE_VALUE == (l_h = CreateFileA(a_path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)) )
		{
		errno = (GetLastError() == ERROR_PATH_NOT_FOUND) ? ENOENT : EACCES;
		return	-1;
		}

	if ( 0 > (l_fd = _open_osfhandle((intptr_t) l_h, _O_APPEND)) )
		CloseHandle(l_h);

	return	l_fd;
}
#else
#define	s_logopen(path)	open((path), O_RDWR | O_CREAT | O_APPEND | O_CLOEXEC, S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH)
#endif

int	__util$deflog	(
		const char *	logfile,
		const char *	sloghost
				)
{

int	fd = -1;

	/* Is there SYSLOG Host IP ? */
	if ( sloghost )
		{
		if ( 1 == inet_pton(AF_INET, sloghost, &slogsock.sin_addr) )
			{
			slogsock.sin_port = htons(514);
			slogsock.sin_family = AF_INET;
			}
		else	$LOG_FAO(STS$K_ERROR, "'!AZ' is not an IPv4 address, no SYSLOG host", sloghost);
		}

	if ( !logfile )
		return	STS$K_SUCCESS;

	if ( !*logfile)
		return	STS$K_SUCCESS;

	if ( 0 > (fd = s_logopen(logfile)) )
		return	$LOG_FAO(STS$K_ERROR, "Error opening log file '!AZ', errno = !SL.", logfile, errno);

	lseek(fd, 0L, SEEK_END);

	/* Called again: the file it opened the time before is not needed any more;
	 * a descriptor given to __util$setlogfd() is the caller's, not closed.
	 */
	if ( s_logpathlen && (g_logoutput > STDERR_FILENO) && (g_logoutput != fd) )
		{
		int	l_old = g_logoutput;

		s_util$setfd (fd);				/* The ring writes out to the old file first	*/
		close (l_old);
		}
	else	s_util$setfd (fd);

	/* Kept for __util$rotatelogfile(); a name too long for it disables rotation	*/
	s_logpathlen = strnlen(logfile, sizeof(s_logpath));

	if ( s_logpathlen < sizeof(s_logpath) )
		memcpy(s_logpath, logfile, s_logpathlen + 1);
	else	s_logpathlen = 0;

	dup2(fd, STDERR_FILENO);
	dup2(fd, STDOUT_FILENO);


	return $LOG_FAO(STS$K_SUCCESS, "Log file '!AZ' has been opened.", logfile);
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Point the logging at an already-open descriptor, without opening a file or touching the standard streams
**	(unlike __util$deflog()); e.g. __util$setlogfd(STDERR_FILENO) for a utility whose stdout carries data.
**
**  FORMAL PARAMETERS:
**
**	a_fd	An already-open descriptor to receive the log records
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Sets the global g_logoutput descriptor.
**
**  RETURN VALUE:
**	STS$K_SUCCESS; STS$K_ERROR if a_fd is negative.
**--
*/
int	__util$setlogfd	(
		int	a_fd
			)
{
	if ( a_fd < 0 )
		return	STS$K_ERROR;

	s_util$setfd (a_fd);						/* With the ring on: what waits goes out first	*/
	s_logpathlen = 0;						/* Not a file of ours: never rotated	*/

	return	STS$K_SUCCESS;
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Truncate and rewind the current log file once it grows past a limit, so
**	that a long-running process cannot fill the disk. A no-op when the log
**	goes to standard output or the limit is zero.
**
**  FORMAL PARAMETERS:
**
**	limit	Maximum log-file size in bytes before it is rewound
**
**  IMPLICIT INPUTS/OUTPUTS:
**	May truncate the file behind the global g_logoutput descriptor.
**
**  RETURN VALUE:
**	STS$K_SUCCESS.
**--
*/
int	__util$rewindlogfile	(
			size_t	limit
				)
{
int	status;

	if ( (g_logoutput == STDOUT_FILENO) || !limit )
		return	STS$K_SUCCESS;

	if ( 0 > (status = lseek (g_logoutput, 0, SEEK_CUR)) )
		return	$LOG_FAO(STS$K_ERROR, "lseek() -> !SL", errno);

	if ( status < (int) limit )
		return	STS$K_SUCCESS;

	if ( 0 > (status = lseek(g_logoutput, 0L, SEEK_SET)) )
		$LOG_FAO(STS$K_ERROR, "fseek() -> !SL", errno);

#ifndef	_WIN32
	if ( 0  > (ftruncate(g_logoutput, status )) )
		$LOG_FAO(STS$K_ERROR, "ftruncate(!SL, !SL) -> !SL", g_logoutput, status, errno);
#endif


	return	STS$K_SUCCESS;
}



/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Rotate the log file once it grows past a limit; call it periodically.  Past the limit, <file>.<keep-1> is
**	renamed to <file>.<keep> ... <file> to <file>.1 (the oldest is replaced) and a fresh <file> is opened on the very
**	descriptor the logging writes to, and on stdout and stderr with it.  Nothing is copied; a record of another
**	thread lands either at the end of the old file or at the start of the new one, never torn.  keep = 0 truncates
**	in place (the size is checked on every call, unlike __util$rewindlogfile()).  A no-op when the log goes to the
**	standard output, the limit is zero or the file is still short of it.
**
**  FORMAL PARAMETERS:
**
**	a_limit	Size in bytes past which the file is rotated, 0 - never
**	a_keep	How many old files to keep: <file>.1 ... <file>.<keep>, 0...99
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Inputs:	the file name remembered by __util$deflog()
**	Outputs: g_logoutput, STDOUT_FILENO and STDERR_FILENO point at the new file
**
**  RETURN VALUE:
**	STS$K_SUCCESS	rotated, or nothing to do yet
**	STS$K_ERROR	a_keep out of range, or a system service failed (errno is in the record logged);
**			the logging goes on into the file it was writing to
**--
*/
int	__util$rotatelogfile	(
		size_t		a_limit,
		unsigned	a_keep
			)
{
struct stat	l_st;
char		l_old [sizeof(s_logpath) + 8], l_new [sizeof(s_logpath) + 8];
int		l_fd, l_sts = STS$K_SUCCESS;

	if ( a_keep > 99 )
		return	$LOG_FAO(STS$K_ERROR, "Log rotation: keep !UL is out of 0...99", a_keep);

	if ( !a_limit || !s_logpathlen || (g_logoutput <= STDERR_FILENO) )
		return	STS$K_SUCCESS;

	if ( 0 > fstat(g_logoutput, &l_st) )
		return	$LOG_FAO(STS$K_ERROR, "Log rotation: fstat(!SL) -> !SL", g_logoutput, errno);

	if ( (size_t) l_st.st_size < a_limit )
		return	STS$K_SUCCESS;

	/* Only one thread rotates; the others find it under way and go on	*/
	if ( $LOGROT_CLAIM() )
		return	STS$K_SUCCESS;

	if ( !a_keep )
		{
		/* O_APPEND: the next record goes to the new end, offset 0	*/
#ifdef	_WIN32
		if ( 0 > _chsize(g_logoutput, 0) )
#else
		if ( 0 > ftruncate(g_logoutput, 0) )
#endif
			l_sts = $LOG_FAO(STS$K_ERROR, "Log rotation: ftruncate(!SL, 0) -> !SL", g_logoutput, errno);
		else	$LOG_FAO(STS$K_INFO, "Log file '!AZ' has been truncated at !UQ octets.", s_logpath,
				(unsigned long long) l_st.st_size);

		$LOGROT_RELEASE();

		return	l_sts;
		}

	/* <file>.<keep-1> -> <file>.<keep>, ..., <file>.1 -> <file>.2; a gap
	 * in the row (fewer files than keep so far) is not an error.
	 */
	for ( unsigned i = a_keep - 1; i; i-- )
		{
		snprintf(l_old, sizeof(l_old), "%s.%u", s_logpath, i);
		snprintf(l_new, sizeof(l_new), "%s.%u", s_logpath, i + 1);
#ifdef	_WIN32
		remove(l_new);
#endif
		if ( (0 > rename(l_old, l_new)) && (ENOENT != errno) )
			$LOG_FAO(STS$K_WARN, "Log rotation: rename('!AZ', '!AZ') -> !SL", l_old, l_new, errno);
		}

	snprintf(l_new, sizeof(l_new), "%s.1", s_logpath);
#ifdef	_WIN32
	remove(l_new);
#endif

	if ( 0 > rename(s_logpath, l_new) )
		{
		l_sts = $LOG_FAO(STS$K_ERROR, "Log rotation: rename('!AZ', '!AZ') -> !SL", s_logpath, l_new, errno);
		$LOGROT_RELEASE();

		return	l_sts;
		}

	/* The old file is <file>.1 now and still open behind the descriptor:
	 * the records written until the dup2() below land there, in order.
	 */
	if ( 0 > (l_fd = s_logopen(s_logpath)) )
		{
		l_sts = $LOG_FAO(STS$K_ERROR, "Log rotation: open('!AZ') -> !SL, logging goes on into '!AZ'", s_logpath, errno, l_new);
		$LOGROT_RELEASE();

		return	l_sts;
		}

	if ( 0 > dup2(l_fd, g_logoutput) )
		{
		l_sts = $LOG_FAO(STS$K_ERROR, "Log rotation: dup2(!SL, !SL) -> !SL, logging goes on into '!AZ'", l_fd, g_logoutput, errno, l_new);
		close (l_fd);
		$LOGROT_RELEASE();

		return	l_sts;
		}

	dup2(l_fd, STDOUT_FILENO);
	dup2(l_fd, STDERR_FILENO);
	close (l_fd);

	$LOGROT_RELEASE();

	return	$LOG_FAO(STS$K_INFO, "Log file '!AZ' has been rotated at !UQ octets, the previous one is '!AZ'.", s_logpath,
			(unsigned long long) l_st.st_size, l_new);
}



/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Test whether a string matches a wildcard pattern.  Wildcards are in the PATTERN only: '*' any run of
**	octets (an empty one too), '%' or '?' exactly one octet.  Any other octet stands for itself, there is no
**	escape; a '*', '%' or '?' in the STRING is an ordinary octet.  Case-sensitive, the whole string must match.
**	No recursion, no allocation; the time is bounded by the product of the lengths.
**
**  FORMAL PARAMETERS:
**
**	a_str		Zero-terminated subject string
**	a_pattern	Zero-terminated pattern, with '*', '%' and '?' wildcards
**
**  IMPLICIT INPUTS/OUTPUTS:
**	NONE
**
**  RETURN VALUE:
**	1 if the string matches the pattern, 0 if it does not (also for a NULL argument).
**--
*/
int	__util$pattern_match	(
		char	*	a_str,
		char	*	a_pattern
				)
{
const unsigned char	*l_s = (const unsigned char *) a_str, *l_p = (const unsigned char *) a_pattern,
	*l_starp = NULL, *l_stars = NULL;

	if ( !l_s || !l_p )
		return	0;

	while ( *l_s )
		{
		if ( '*' == *l_p )			/* Note the star, first let it take nothing	*/
			{
			l_starp = l_p++;
			l_stars = l_s;
			}
		else if ( ('%' == *l_p) || ('?' == *l_p) || (*l_p == *l_s) )
			{
			l_p++;
			l_s++;
			}
		else if ( l_starp )			/* The star takes one octet more and the rest is tried again */
			{
			l_p = l_starp + 1;
			l_s = ++l_stars;
			}
		else	return	0;
		}

	while ( '*' == *l_p )				/* What is left of the pattern may only be stars	*/
		l_p++;

	return	!*l_p;
}



#ifndef	_WIN32
#pragma GCC diagnostic pop
#endif






/*
**  CRC-32 - __util$crc32c() and the engines behind it.
**
**  NOTE: despite the "crc32c" name, the routine computes the standard IEEE 802.3 / zlib
**  CRC-32 (reflected polynomial 0xEDB88320), NOT Castagnoli CRC-32C. The check value
**  __util$crc32c(0, "123456789", 9) == 0xCBF43926 confirms IEEE. The name is kept as-is
**  for backward compatibility with existing callers.
**
**  Three engines compute the very same value; the fastest the processor has is picked on
**  the first call, at run time, so the result does not depend on the flags the library
**  was compiled with:
**
**	x86-64	PCLMULQDQ folding, after Intel's "Fast CRC Computation for Generic
**		Polynomials Using PCLMULQDQ Instruction" - the method of the Linux kernel
**		and of zlib-ng for this polynomial; four 128-bit lanes, then Barrett.
**	ARMv8	the CRC32 instructions (crc32b/crc32x - the IEEE ones, not crc32c*), asked
**		for with a target attribute and used only when AT_HWCAP says HWCAP_CRC32.
**		Before V.01-32 they were used only under __ARM_FEATURE_CRC32, which the
**		default -march of Debian and Armbian does not define.
**	any	slice-by-8 tables, endian-neutral.
**
**  STARLET_CRC32=SOFTWARE in the environment forces the tables - for a test that pins the
**  engines against each other, or to rule an engine out when looking into a problem.
*/
#include	<stdint.h>

#define	UTIL$K_CRC_SW		0			/* Slice-by-8					*/
#define	UTIL$K_CRC_CLMUL	1			/* x86-64 PCLMULQDQ				*/
#define	UTIL$K_CRC_ARM		2			/* ARMv8 CRC32 instructions			*/

/*
 *  Slice-by-8 tables. Slice 0 is the classic reflected CRC-32 (0xEDB88320) byte table;
 *  slices 1..7 are derived from it. The bytes are composed little-endian explicitly in the
 *  loop below, so the routine is endian-neutral (verified on MIPS big-endian).
 */
static const unsigned int s_crc_tab8 [8][256] = {
	{
	0x00000000, 0x77073096, 0xee0e612c, 0x990951ba, 0x076dc419, 0x706af48f,
	0xe963a535, 0x9e6495a3, 0x0edb8832, 0x79dcb8a4, 0xe0d5e91e, 0x97d2d988,
	0x09b64c2b, 0x7eb17cbd, 0xe7b82d07, 0x90bf1d91, 0x1db71064, 0x6ab020f2,
	0xf3b97148, 0x84be41de, 0x1adad47d, 0x6ddde4eb, 0xf4d4b551, 0x83d385c7,
	0x136c9856, 0x646ba8c0, 0xfd62f97a, 0x8a65c9ec, 0x14015c4f, 0x63066cd9,
	0xfa0f3d63, 0x8d080df5, 0x3b6e20c8, 0x4c69105e, 0xd56041e4, 0xa2677172,
	0x3c03e4d1, 0x4b04d447, 0xd20d85fd, 0xa50ab56b, 0x35b5a8fa, 0x42b2986c,
	0xdbbbc9d6, 0xacbcf940, 0x32d86ce3, 0x45df5c75, 0xdcd60dcf, 0xabd13d59,
	0x26d930ac, 0x51de003a, 0xc8d75180, 0xbfd06116, 0x21b4f4b5, 0x56b3c423,
	0xcfba9599, 0xb8bda50f, 0x2802b89e, 0x5f058808, 0xc60cd9b2, 0xb10be924,
	0x2f6f7c87, 0x58684c11, 0xc1611dab, 0xb6662d3d, 0x76dc4190, 0x01db7106,
	0x98d220bc, 0xefd5102a, 0x71b18589, 0x06b6b51f, 0x9fbfe4a5, 0xe8b8d433,
	0x7807c9a2, 0x0f00f934, 0x9609a88e, 0xe10e9818, 0x7f6a0dbb, 0x086d3d2d,
	0x91646c97, 0xe6635c01, 0x6b6b51f4, 0x1c6c6162, 0x856530d8, 0xf262004e,
	0x6c0695ed, 0x1b01a57b, 0x8208f4c1, 0xf50fc457, 0x65b0d9c6, 0x12b7e950,
	0x8bbeb8ea, 0xfcb9887c, 0x62dd1ddf, 0x15da2d49, 0x8cd37cf3, 0xfbd44c65,
	0x4db26158, 0x3ab551ce, 0xa3bc0074, 0xd4bb30e2, 0x4adfa541, 0x3dd895d7,
	0xa4d1c46d, 0xd3d6f4fb, 0x4369e96a, 0x346ed9fc, 0xad678846, 0xda60b8d0,
	0x44042d73, 0x33031de5, 0xaa0a4c5f, 0xdd0d7cc9, 0x5005713c, 0x270241aa,
	0xbe0b1010, 0xc90c2086, 0x5768b525, 0x206f85b3, 0xb966d409, 0xce61e49f,
	0x5edef90e, 0x29d9c998, 0xb0d09822, 0xc7d7a8b4, 0x59b33d17, 0x2eb40d81,
	0xb7bd5c3b, 0xc0ba6cad, 0xedb88320, 0x9abfb3b6, 0x03b6e20c, 0x74b1d29a,
	0xead54739, 0x9dd277af, 0x04db2615, 0x73dc1683, 0xe3630b12, 0x94643b84,
	0x0d6d6a3e, 0x7a6a5aa8, 0xe40ecf0b, 0x9309ff9d, 0x0a00ae27, 0x7d079eb1,
	0xf00f9344, 0x8708a3d2, 0x1e01f268, 0x6906c2fe, 0xf762575d, 0x806567cb,
	0x196c3671, 0x6e6b06e7, 0xfed41b76, 0x89d32be0, 0x10da7a5a, 0x67dd4acc,
	0xf9b9df6f, 0x8ebeeff9, 0x17b7be43, 0x60b08ed5, 0xd6d6a3e8, 0xa1d1937e,
	0x38d8c2c4, 0x4fdff252, 0xd1bb67f1, 0xa6bc5767, 0x3fb506dd, 0x48b2364b,
	0xd80d2bda, 0xaf0a1b4c, 0x36034af6, 0x41047a60, 0xdf60efc3, 0xa867df55,
	0x316e8eef, 0x4669be79, 0xcb61b38c, 0xbc66831a, 0x256fd2a0, 0x5268e236,
	0xcc0c7795, 0xbb0b4703, 0x220216b9, 0x5505262f, 0xc5ba3bbe, 0xb2bd0b28,
	0x2bb45a92, 0x5cb36a04, 0xc2d7ffa7, 0xb5d0cf31, 0x2cd99e8b, 0x5bdeae1d,
	0x9b64c2b0, 0xec63f226, 0x756aa39c, 0x026d930a, 0x9c0906a9, 0xeb0e363f,
	0x72076785, 0x05005713, 0x95bf4a82, 0xe2b87a14, 0x7bb12bae, 0x0cb61b38,
	0x92d28e9b, 0xe5d5be0d, 0x7cdcefb7, 0x0bdbdf21, 0x86d3d2d4, 0xf1d4e242,
	0x68ddb3f8, 0x1fda836e, 0x81be16cd, 0xf6b9265b, 0x6fb077e1, 0x18b74777,
	0x88085ae6, 0xff0f6a70, 0x66063bca, 0x11010b5c, 0x8f659eff, 0xf862ae69,
	0x616bffd3, 0x166ccf45, 0xa00ae278, 0xd70dd2ee, 0x4e048354, 0x3903b3c2,
	0xa7672661, 0xd06016f7, 0x4969474d, 0x3e6e77db, 0xaed16a4a, 0xd9d65adc,
	0x40df0b66, 0x37d83bf0, 0xa9bcae53, 0xdebb9ec5, 0x47b2cf7f, 0x30b5ffe9,
	0xbdbdf21c, 0xcabac28a, 0x53b39330, 0x24b4a3a6, 0xbad03605, 0xcdd70693,
	0x54de5729, 0x23d967bf, 0xb3667a2e, 0xc4614ab8, 0x5d681b02, 0x2a6f2b94,
	0xb40bbe37, 0xc30c8ea1, 0x5a05df1b, 0x2d02ef8d
	},
	{
	0x00000000, 0x191b3141, 0x32366282, 0x2b2d53c3, 0x646cc504, 0x7d77f445,
	0x565aa786, 0x4f4196c7, 0xc8d98a08, 0xd1c2bb49, 0xfaefe88a, 0xe3f4d9cb,
	0xacb54f0c, 0xb5ae7e4d, 0x9e832d8e, 0x87981ccf, 0x4ac21251, 0x53d92310,
	0x78f470d3, 0x61ef4192, 0x2eaed755, 0x37b5e614, 0x1c98b5d7, 0x05838496,
	0x821b9859, 0x9b00a918, 0xb02dfadb, 0xa936cb9a, 0xe6775d5d, 0xff6c6c1c,
	0xd4413fdf, 0xcd5a0e9e, 0x958424a2, 0x8c9f15e3, 0xa7b24620, 0xbea97761,
	0xf1e8e1a6, 0xe8f3d0e7, 0xc3de8324, 0xdac5b265, 0x5d5daeaa, 0x44469feb,
	0x6f6bcc28, 0x7670fd69, 0x39316bae, 0x202a5aef, 0x0b07092c, 0x121c386d,
	0xdf4636f3, 0xc65d07b2, 0xed705471, 0xf46b6530, 0xbb2af3f7, 0xa231c2b6,
	0x891c9175, 0x9007a034, 0x179fbcfb, 0x0e848dba, 0x25a9de79, 0x3cb2ef38,
	0x73f379ff, 0x6ae848be, 0x41c51b7d, 0x58de2a3c, 0xf0794f05, 0xe9627e44,
	0xc24f2d87, 0xdb541cc6, 0x94158a01, 0x8d0ebb40, 0xa623e883, 0xbf38d9c2,
	0x38a0c50d, 0x21bbf44c, 0x0a96a78f, 0x138d96ce, 0x5ccc0009, 0x45d73148,
	0x6efa628b, 0x77e153ca, 0xbabb5d54, 0xa3a06c15, 0x888d3fd6, 0x91960e97,
	0xded79850, 0xc7cca911, 0xece1fad2, 0xf5facb93, 0x7262d75c, 0x6b79e61d,
	0x4054b5de, 0x594f849f, 0x160e1258, 0x0f152319, 0x243870da, 0x3d23419b,
	0x65fd6ba7, 0x7ce65ae6, 0x57cb0925, 0x4ed03864, 0x0191aea3, 0x188a9fe2,
	0x33a7cc21, 0x2abcfd60, 0xad24e1af, 0xb43fd0ee, 0x9f12832d, 0x8609b26c,
	0xc94824ab, 0xd05315ea, 0xfb7e4629, 0xe2657768, 0x2f3f79f6, 0x362448b7,
	0x1d091b74, 0x04122a35, 0x4b53bcf2, 0x52488db3, 0x7965de70, 0x607eef31,
	0xe7e6f3fe, 0xfefdc2bf, 0xd5d0917c, 0xcccba03d, 0x838a36fa, 0x9a9107bb,
	0xb1bc5478, 0xa8a76539, 0x3b83984b, 0x2298a90a, 0x09b5fac9, 0x10aecb88,
	0x5fef5d4f, 0x46f46c0e, 0x6dd93fcd, 0x74c20e8c, 0xf35a1243, 0xea412302,
	0xc16c70c1, 0xd8774180, 0x9736d747, 0x8e2de606, 0xa500b5c5, 0xbc1b8484,
	0x71418a1a, 0x685abb5b, 0x4377e898, 0x5a6cd9d9, 0x152d4f1e, 0x0c367e5f,
	0x271b2d9c, 0x3e001cdd, 0xb9980012, 0xa0833153, 0x8bae6290, 0x92b553d1,
	0xddf4c516, 0xc4eff457, 0xefc2a794, 0xf6d996d5, 0xae07bce9, 0xb71c8da8,
	0x9c31de6b, 0x852aef2a, 0xca6b79ed, 0xd37048ac, 0xf85d1b6f, 0xe1462a2e,
	0x66de36e1, 0x7fc507a0, 0x54e85463, 0x4df36522, 0x02b2f3e5, 0x1ba9c2a4,
	0x30849167, 0x299fa026, 0xe4c5aeb8, 0xfdde9ff9, 0xd6f3cc3a, 0xcfe8fd7b,
	0x80a96bbc, 0x99b25afd, 0xb29f093e, 0xab84387f, 0x2c1c24b0, 0x350715f1,
	0x1e2a4632, 0x07317773, 0x4870e1b4, 0x516bd0f5, 0x7a468336, 0x635db277,
	0xcbfad74e, 0xd2e1e60f, 0xf9ccb5cc, 0xe0d7848d, 0xaf96124a, 0xb68d230b,
	0x9da070c8, 0x84bb4189, 0x03235d46, 0x1a386c07, 0x31153fc4, 0x280e0e85,
	0x674f9842, 0x7e54a903, 0x5579fac0, 0x4c62cb81, 0x8138c51f, 0x9823f45e,
	0xb30ea79d, 0xaa1596dc, 0xe554001b, 0xfc4f315a, 0xd7626299, 0xce7953d8,
	0x49e14f17, 0x50fa7e56, 0x7bd72d95, 0x62cc1cd4, 0x2d8d8a13, 0x3496bb52,
	0x1fbbe891, 0x06a0d9d0, 0x5e7ef3ec, 0x4765c2ad, 0x6c48916e, 0x7553a02f,
	0x3a1236e8, 0x230907a9, 0x0824546a, 0x113f652b, 0x96a779e4, 0x8fbc48a5,
	0xa4911b66, 0xbd8a2a27, 0xf2cbbce0, 0xebd08da1, 0xc0fdde62, 0xd9e6ef23,
	0x14bce1bd, 0x0da7d0fc, 0x268a833f, 0x3f91b27e, 0x70d024b9, 0x69cb15f8,
	0x42e6463b, 0x5bfd777a, 0xdc656bb5, 0xc57e5af4, 0xee530937, 0xf7483876,
	0xb809aeb1, 0xa1129ff0, 0x8a3fcc33, 0x9324fd72
	},
	{
	0x00000000, 0x01c26a37, 0x0384d46e, 0x0246be59, 0x0709a8dc, 0x06cbc2eb,
	0x048d7cb2, 0x054f1685, 0x0e1351b8, 0x0fd13b8f, 0x0d9785d6, 0x0c55efe1,
	0x091af964, 0x08d89353, 0x0a9e2d0a, 0x0b5c473d, 0x1c26a370, 0x1de4c947,
	0x1fa2771e, 0x1e601d29, 0x1b2f0bac, 0x1aed619b, 0x18abdfc2, 0x1969b5f5,
	0x1235f2c8, 0x13f798ff, 0x11b126a6, 0x10734c91, 0x153c5a14, 0x14fe3023,
	0x16b88e7a, 0x177ae44d, 0x384d46e0, 0x398f2cd7, 0x3bc9928e, 0x3a0bf8b9,
	0x3f44ee3c, 0x3e86840b, 0x3cc03a52, 0x3d025065, 0x365e1758, 0x379c7d6f,
	0x35dac336, 0x3418a901, 0x3157bf84, 0x3095d5b3, 0x32d36bea, 0x331101dd,
	0x246be590, 0x25a98fa7, 0x27ef31fe, 0x262d5bc9, 0x23624d4c, 0x22a0277b,
	0x20e69922, 0x2124f315, 0x2a78b428, 0x2bbade1f, 0x29fc6046, 0x283e0a71,
	0x2d711cf4, 0x2cb376c3, 0x2ef5c89a, 0x2f37a2ad, 0x709a8dc0, 0x7158e7f7,
	0x731e59ae, 0x72dc3399, 0x7793251c, 0x76514f2b, 0x7417f172, 0x75d59b45,
	0x7e89dc78, 0x7f4bb64f, 0x7d0d0816, 0x7ccf6221, 0x798074a4, 0x78421e93,
	0x7a04a0ca, 0x7bc6cafd, 0x6cbc2eb0, 0x6d7e4487, 0x6f38fade, 0x6efa90e9,
	0x6bb5866c, 0x6a77ec5b, 0x68315202, 0x69f33835, 0x62af7f08, 0x636d153f,
	0x612bab66, 0x60e9c151, 0x65a6d7d4, 0x6464bde3, 0x662203ba, 0x67e0698d,
	0x48d7cb20, 0x4915a117, 0x4b531f4e, 0x4a917579, 0x4fde63fc, 0x4e1c09cb,
	0x4c5ab792, 0x4d98dda5, 0x46c49a98, 0x4706f0af, 0x45404ef6, 0x448224c1,
	0x41cd3244, 0x400f5873, 0x4249e62a, 0x438b8c1d, 0x54f16850, 0x55330267,
	0x5775bc3e, 0x56b7d609, 0x53f8c08c, 0x523aaabb, 0x507c14e2, 0x51be7ed5,
	0x5ae239e8, 0x5b2053df, 0x5966ed86, 0x58a487b1, 0x5deb9134, 0x5c29fb03,
	0x5e6f455a, 0x5fad2f6d, 0xe1351b80, 0xe0f771b7, 0xe2b1cfee, 0xe373a5d9,
	0xe63cb35c, 0xe7fed96b, 0xe5b86732, 0xe47a0d05, 0xef264a38, 0xeee4200f,
	0xeca29e56, 0xed60f461, 0xe82fe2e4, 0xe9ed88d3, 0xebab368a, 0xea695cbd,
	0xfd13b8f0, 0xfcd1d2c7, 0xfe976c9e, 0xff5506a9, 0xfa1a102c, 0xfbd87a1b,
	0xf99ec442, 0xf85cae75, 0xf300e948, 0xf2c2837f, 0xf0843d26, 0xf1465711,
	0xf4094194, 0xf5cb2ba3, 0xf78d95fa, 0xf64fffcd, 0xd9785d60, 0xd8ba3757,
	0xdafc890e, 0xdb3ee339, 0xde71f5bc, 0xdfb39f8b, 0xddf521d2, 0xdc374be5,
	0xd76b0cd8, 0xd6a966ef, 0xd4efd8b6, 0xd52db281, 0xd062a404, 0xd1a0ce33,
	0xd3e6706a, 0xd2241a5d, 0xc55efe10, 0xc49c9427, 0xc6da2a7e, 0xc7184049,
	0xc25756cc, 0xc3953cfb, 0xc1d382a2, 0xc011e895, 0xcb4dafa8, 0xca8fc59f,
	0xc8c97bc6, 0xc90b11f1, 0xcc440774, 0xcd866d43, 0xcfc0d31a, 0xce02b92d,
	0x91af9640, 0x906dfc77, 0x922b422e, 0x93e92819, 0x96a63e9c, 0x976454ab,
	0x9522eaf2, 0x94e080c5, 0x9fbcc7f8, 0x9e7eadcf, 0x9c381396, 0x9dfa79a1,
	0x98b56f24, 0x99770513, 0x9b31bb4a, 0x9af3d17d, 0x8d893530, 0x8c4b5f07,
	0x8e0de15e, 0x8fcf8b69, 0x8a809dec, 0x8b42f7db, 0x89044982, 0x88c623b5,
	0x839a6488, 0x82580ebf, 0x801eb0e6, 0x81dcdad1, 0x8493cc54, 0x8551a663,
	0x8717183a, 0x86d5720d, 0xa9e2d0a0, 0xa820ba97, 0xaa6604ce, 0xaba46ef9,
	0xaeeb787c, 0xaf29124b, 0xad6fac12, 0xacadc625, 0xa7f18118, 0xa633eb2f,
	0xa4755576, 0xa5b73f41, 0xa0f829c4, 0xa13a43f3, 0xa37cfdaa, 0xa2be979d,
	0xb5c473d0, 0xb40619e7, 0xb640a7be, 0xb782cd89, 0xb2cddb0c, 0xb30fb13b,
	0xb1490f62, 0xb08b6555, 0xbbd72268, 0xba15485f, 0xb853f606, 0xb9919c31,
	0xbcde8ab4, 0xbd1ce083, 0xbf5a5eda, 0xbe9834ed
	},
	{
	0x00000000, 0xb8bc6765, 0xaa09c88b, 0x12b5afee, 0x8f629757, 0x37def032,
	0x256b5fdc, 0x9dd738b9, 0xc5b428ef, 0x7d084f8a, 0x6fbde064, 0xd7018701,
	0x4ad6bfb8, 0xf26ad8dd, 0xe0df7733, 0x58631056, 0x5019579f, 0xe8a530fa,
	0xfa109f14, 0x42acf871, 0xdf7bc0c8, 0x67c7a7ad, 0x75720843, 0xcdce6f26,
	0x95ad7f70, 0x2d111815, 0x3fa4b7fb, 0x8718d09e, 0x1acfe827, 0xa2738f42,
	0xb0c620ac, 0x087a47c9, 0xa032af3e, 0x188ec85b, 0x0a3b67b5, 0xb28700d0,
	0x2f503869, 0x97ec5f0c, 0x8559f0e2, 0x3de59787, 0x658687d1, 0xdd3ae0b4,
	0xcf8f4f5a, 0x7733283f, 0xeae41086, 0x525877e3, 0x40edd80d, 0xf851bf68,
	0xf02bf8a1, 0x48979fc4, 0x5a22302a, 0xe29e574f, 0x7f496ff6, 0xc7f50893,
	0xd540a77d, 0x6dfcc018, 0x359fd04e, 0x8d23b72b, 0x9f9618c5, 0x272a7fa0,
	0xbafd4719, 0x0241207c, 0x10f48f92, 0xa848e8f7, 0x9b14583d, 0x23a83f58,
	0x311d90b6, 0x89a1f7d3, 0x1476cf6a, 0xaccaa80f, 0xbe7f07e1, 0x06c36084,
	0x5ea070d2, 0xe61c17b7, 0xf4a9b859, 0x4c15df3c, 0xd1c2e785, 0x697e80e0,
	0x7bcb2f0e, 0xc377486b, 0xcb0d0fa2, 0x73b168c7, 0x6104c729, 0xd9b8a04c,
	0x446f98f5, 0xfcd3ff90, 0xee66507e, 0x56da371b, 0x0eb9274d, 0xb6054028,
	0xa4b0efc6, 0x1c0c88a3, 0x81dbb01a, 0x3967d77f, 0x2bd27891, 0x936e1ff4,
	0x3b26f703, 0x839a9066, 0x912f3f88, 0x299358ed, 0xb4446054, 0x0cf80731,
	0x1e4da8df, 0xa6f1cfba, 0xfe92dfec, 0x462eb889, 0x549b1767, 0xec277002,
	0x71f048bb, 0xc94c2fde, 0xdbf98030, 0x6345e755, 0x6b3fa09c, 0xd383c7f9,
	0xc1366817, 0x798a0f72, 0xe45d37cb, 0x5ce150ae, 0x4e54ff40, 0xf6e89825,
	0xae8b8873, 0x1637ef16, 0x048240f8, 0xbc3e279d, 0x21e91f24, 0x99557841,
	0x8be0d7af, 0x335cb0ca, 0xed59b63b, 0x55e5d15e, 0x47507eb0, 0xffec19d5,
	0x623b216c, 0xda874609, 0xc832e9e7, 0x708e8e82, 0x28ed9ed4, 0x9051f9b1,
	0x82e4565f, 0x3a58313a, 0xa78f0983, 0x1f336ee6, 0x0d86c108, 0xb53aa66d,
	0xbd40e1a4, 0x05fc86c1, 0x1749292f, 0xaff54e4a, 0x322276f3, 0x8a9e1196,
	0x982bbe78, 0x2097d91d, 0x78f4c94b, 0xc048ae2e, 0xd2fd01c0, 0x6a4166a5,
	0xf7965e1c, 0x4f2a3979, 0x5d9f9697, 0xe523f1f2, 0x4d6b1905, 0xf5d77e60,
	0xe762d18e, 0x5fdeb6eb, 0xc2098e52, 0x7ab5e937, 0x680046d9, 0xd0bc21bc,
	0x88df31ea, 0x3063568f, 0x22d6f961, 0x9a6a9e04, 0x07bda6bd, 0xbf01c1d8,
	0xadb46e36, 0x15080953, 0x1d724e9a, 0xa5ce29ff, 0xb77b8611, 0x0fc7e174,
	0x9210d9cd, 0x2aacbea8, 0x38191146, 0x80a57623, 0xd8c66675, 0x607a0110,
	0x72cfaefe, 0xca73c99b, 0x57a4f122, 0xef189647, 0xfdad39a9, 0x45115ecc,
	0x764dee06, 0xcef18963, 0xdc44268d, 0x64f841e8, 0xf92f7951, 0x41931e34,
	0x5326b1da, 0xeb9ad6bf, 0xb3f9c6e9, 0x0b45a18c, 0x19f00e62, 0xa14c6907,
	0x3c9b51be, 0x842736db, 0x96929935, 0x2e2efe50, 0x2654b999, 0x9ee8defc,
	0x8c5d7112, 0x34e11677, 0xa9362ece, 0x118a49ab, 0x033fe645, 0xbb838120,
	0xe3e09176, 0x5b5cf613, 0x49e959fd, 0xf1553e98, 0x6c820621, 0xd43e6144,
	0xc68bceaa, 0x7e37a9cf, 0xd67f4138, 0x6ec3265d, 0x7c7689b3, 0xc4caeed6,
	0x591dd66f, 0xe1a1b10a, 0xf3141ee4, 0x4ba87981, 0x13cb69d7, 0xab770eb2,
	0xb9c2a15c, 0x017ec639, 0x9ca9fe80, 0x241599e5, 0x36a0360b, 0x8e1c516e,
	0x866616a7, 0x3eda71c2, 0x2c6fde2c, 0x94d3b949, 0x090481f0, 0xb1b8e695,
	0xa30d497b, 0x1bb12e1e, 0x43d23e48, 0xfb6e592d, 0xe9dbf6c3, 0x516791a6,
	0xccb0a91f, 0x740cce7a, 0x66b96194, 0xde0506f1
	},
	{
	0x00000000, 0x3d6029b0, 0x7ac05360, 0x47a07ad0, 0xf580a6c0, 0xc8e08f70,
	0x8f40f5a0, 0xb220dc10, 0x30704bc1, 0x0d106271, 0x4ab018a1, 0x77d03111,
	0xc5f0ed01, 0xf890c4b1, 0xbf30be61, 0x825097d1, 0x60e09782, 0x5d80be32,
	0x1a20c4e2, 0x2740ed52, 0x95603142, 0xa80018f2, 0xefa06222, 0xd2c04b92,
	0x5090dc43, 0x6df0f5f3, 0x2a508f23, 0x1730a693, 0xa5107a83, 0x98705333,
	0xdfd029e3, 0xe2b00053, 0xc1c12f04, 0xfca106b4, 0xbb017c64, 0x866155d4,
	0x344189c4, 0x0921a074, 0x4e81daa4, 0x73e1f314, 0xf1b164c5, 0xccd14d75,
	0x8b7137a5, 0xb6111e15, 0x0431c205, 0x3951ebb5, 0x7ef19165, 0x4391b8d5,
	0xa121b886, 0x9c419136, 0xdbe1ebe6, 0xe681c256, 0x54a11e46, 0x69c137f6,
	0x2e614d26, 0x13016496, 0x9151f347, 0xac31daf7, 0xeb91a027, 0xd6f18997,
	0x64d15587, 0x59b17c37, 0x1e1106e7, 0x23712f57, 0x58f35849, 0x659371f9,
	0x22330b29, 0x1f532299, 0xad73fe89, 0x9013d739, 0xd7b3ade9, 0xead38459,
	0x68831388, 0x55e33a38, 0x124340e8, 0x2f236958, 0x9d03b548, 0xa0639cf8,
	0xe7c3e628, 0xdaa3cf98, 0x3813cfcb, 0x0573e67b, 0x42d39cab, 0x7fb3b51b,
	0xcd93690b, 0xf0f340bb, 0xb7533a6b, 0x8a3313db, 0x0863840a, 0x3503adba,
	0x72a3d76a, 0x4fc3feda, 0xfde322ca, 0xc0830b7a, 0x872371aa, 0xba43581a,
	0x9932774d, 0xa4525efd, 0xe3f2242d, 0xde920d9d, 0x6cb2d18d, 0x51d2f83d,
	0x167282ed, 0x2b12ab5d, 0xa9423c8c, 0x9422153c, 0xd3826fec, 0xeee2465c,
	0x5cc29a4c, 0x61a2b3fc, 0x2602c92c, 0x1b62e09c, 0xf9d2e0cf, 0xc4b2c97f,
	0x8312b3af, 0xbe729a1f, 0x0c52460f, 0x31326fbf, 0x7692156f, 0x4bf23cdf,
	0xc9a2ab0e, 0xf4c282be, 0xb362f86e, 0x8e02d1de, 0x3c220dce, 0x0142247e,
	0x46e25eae, 0x7b82771e, 0xb1e6b092, 0x8c869922, 0xcb26e3f2, 0xf646ca42,
	0x44661652, 0x79063fe2, 0x3ea64532, 0x03c66c82, 0x8196fb53, 0xbcf6d2e3,
	0xfb56a833, 0xc6368183, 0x74165d93, 0x49767423, 0x0ed60ef3, 0x33b62743,
	0xd1062710, 0xec660ea0, 0xabc67470, 0x96a65dc0, 0x248681d0, 0x19e6a860,
	0x5e46d2b0, 0x6326fb00, 0xe1766cd1, 0xdc164561, 0x9bb63fb1, 0xa6d61601,
	0x14f6ca11, 0x2996e3a1, 0x6e369971, 0x5356b0c1, 0x70279f96, 0x4d47b626,
	0x0ae7ccf6, 0x3787e546, 0x85a73956, 0xb8c710e6, 0xff676a36, 0xc2074386,
	0x4057d457, 0x7d37fde7, 0x3a978737, 0x07f7ae87, 0xb5d77297, 0x88b75b27,
	0xcf1721f7, 0xf2770847, 0x10c70814, 0x2da721a4, 0x6a075b74, 0x576772c4,
	0xe547aed4, 0xd8278764, 0x9f87fdb4, 0xa2e7d404, 0x20b743d5, 0x1dd76a65,
	0x5a7710b5, 0x67173905, 0xd537e515, 0xe857cca5, 0xaff7b675, 0x92979fc5,
	0xe915e8db, 0xd475c16b, 0x93d5bbbb, 0xaeb5920b, 0x1c954e1b, 0x21f567ab,
	0x66551d7b, 0x5b3534cb, 0xd965a31a, 0xe4058aaa, 0xa3a5f07a, 0x9ec5d9ca,
	0x2ce505da, 0x11852c6a, 0x562556ba, 0x6b457f0a, 0x89f57f59, 0xb49556e9,
	0xf3352c39, 0xce550589, 0x7c75d999, 0x4115f029, 0x06b58af9, 0x3bd5a349,
	0xb9853498, 0x84e51d28, 0xc34567f8, 0xfe254e48, 0x4c059258, 0x7165bbe8,
	0x36c5c138, 0x0ba5e888, 0x28d4c7df, 0x15b4ee6f, 0x521494bf, 0x6f74bd0f,
	0xdd54611f, 0xe03448af, 0xa794327f, 0x9af41bcf, 0x18a48c1e, 0x25c4a5ae,
	0x6264df7e, 0x5f04f6ce, 0xed242ade, 0xd044036e, 0x97e479be, 0xaa84500e,
	0x4834505d, 0x755479ed, 0x32f4033d, 0x0f942a8d, 0xbdb4f69d, 0x80d4df2d,
	0xc774a5fd, 0xfa148c4d, 0x78441b9c, 0x4524322c, 0x028448fc, 0x3fe4614c,
	0x8dc4bd5c, 0xb0a494ec, 0xf704ee3c, 0xca64c78c
	},
	{
	0x00000000, 0xcb5cd3a5, 0x4dc8a10b, 0x869472ae, 0x9b914216, 0x50cd91b3,
	0xd659e31d, 0x1d0530b8, 0xec53826d, 0x270f51c8, 0xa19b2366, 0x6ac7f0c3,
	0x77c2c07b, 0xbc9e13de, 0x3a0a6170, 0xf156b2d5, 0x03d6029b, 0xc88ad13e,
	0x4e1ea390, 0x85427035, 0x9847408d, 0x531b9328, 0xd58fe186, 0x1ed33223,
	0xef8580f6, 0x24d95353, 0xa24d21fd, 0x6911f258, 0x7414c2e0, 0xbf481145,
	0x39dc63eb, 0xf280b04e, 0x07ac0536, 0xccf0d693, 0x4a64a43d, 0x81387798,
	0x9c3d4720, 0x57619485, 0xd1f5e62b, 0x1aa9358e, 0xebff875b, 0x20a354fe,
	0xa6372650, 0x6d6bf5f5, 0x706ec54d, 0xbb3216e8, 0x3da66446, 0xf6fab7e3,
	0x047a07ad, 0xcf26d408, 0x49b2a6a6, 0x82ee7503, 0x9feb45bb, 0x54b7961e,
	0xd223e4b0, 0x197f3715, 0xe82985c0, 0x23755665, 0xa5e124cb, 0x6ebdf76e,
	0x73b8c7d6, 0xb8e41473, 0x3e7066dd, 0xf52cb578, 0x0f580a6c, 0xc404d9c9,
	0x4290ab67, 0x89cc78c2, 0x94c9487a, 0x5f959bdf, 0xd901e971, 0x125d3ad4,
	0xe30b8801, 0x28575ba4, 0xaec3290a, 0x659ffaaf, 0x789aca17, 0xb3c619b2,
	0x35526b1c, 0xfe0eb8b9, 0x0c8e08f7, 0xc7d2db52, 0x4146a9fc, 0x8a1a7a59,
	0x971f4ae1, 0x5c439944, 0xdad7ebea, 0x118b384f, 0xe0dd8a9a, 0x2b81593f,
	0xad152b91, 0x6649f834, 0x7b4cc88c, 0xb0101b29, 0x36846987, 0xfdd8ba22,
	0x08f40f5a, 0xc3a8dcff, 0x453cae51, 0x8e607df4, 0x93654d4c, 0x58399ee9,
	0xdeadec47, 0x15f13fe2, 0xe4a78d37, 0x2ffb5e92, 0xa96f2c3c, 0x6233ff99,
	0x7f36cf21, 0xb46a1c84, 0x32fe6e2a, 0xf9a2bd8f, 0x0b220dc1, 0xc07ede64,
	0x46eaacca, 0x8db67f6f, 0x90b34fd7, 0x5bef9c72, 0xdd7beedc, 0x16273d79,
	0xe7718fac, 0x2c2d5c09, 0xaab92ea7, 0x61e5fd02, 0x7ce0cdba, 0xb7bc1e1f,
	0x31286cb1, 0xfa74bf14, 0x1eb014d8, 0xd5ecc77d, 0x5378b5d3, 0x98246676,
	0x852156ce, 0x4e7d856b, 0xc8e9f7c5, 0x03b52460, 0xf2e396b5, 0x39bf4510,
	0xbf2b37be, 0x7477e41b, 0x6972d4a3, 0xa22e0706, 0x24ba75a8, 0xefe6a60d,
	0x1d661643, 0xd63ac5e6, 0x50aeb748, 0x9bf264ed, 0x86f75455, 0x4dab87f0,
	0xcb3ff55e, 0x006326fb, 0xf135942e, 0x3a69478b, 0xbcfd3525, 0x77a1e680,
	0x6aa4d638, 0xa1f8059d, 0x276c7733, 0xec30a496, 0x191c11ee, 0xd240c24b,
	0x54d4b0e5, 0x9f886340, 0x828d53f8, 0x49d1805d, 0xcf45f2f3, 0x04192156,
	0xf54f9383, 0x3e134026, 0xb8873288, 0x73dbe12d, 0x6eded195, 0xa5820230,
	0x2316709e, 0xe84aa33b, 0x1aca1375, 0xd196c0d0, 0x5702b27e, 0x9c5e61db,
	0x815b5163, 0x4a0782c6, 0xcc93f068, 0x07cf23cd, 0xf6999118, 0x3dc542bd,
	0xbb513013, 0x700de3b6, 0x6d08d30e, 0xa65400ab, 0x20c07205, 0xeb9ca1a0,
	0x11e81eb4, 0xdab4cd11, 0x5c20bfbf, 0x977c6c1a, 0x8a795ca2, 0x41258f07,
	0xc7b1fda9, 0x0ced2e0c, 0xfdbb9cd9, 0x36e74f7c, 0xb0733dd2, 0x7b2fee77,
	0x662adecf, 0xad760d6a, 0x2be27fc4, 0xe0beac61, 0x123e1c2f, 0xd962cf8a,
	0x5ff6bd24, 0x94aa6e81, 0x89af5e39, 0x42f38d9c, 0xc467ff32, 0x0f3b2c97,
	0xfe6d9e42, 0x35314de7, 0xb3a53f49, 0x78f9ecec, 0x65fcdc54, 0xaea00ff1,
	0x28347d5f, 0xe368aefa, 0x16441b82, 0xdd18c827, 0x5b8cba89, 0x90d0692c,
	0x8dd55994, 0x46898a31, 0xc01df89f, 0x0b412b3a, 0xfa1799ef, 0x314b4a4a,
	0xb7df38e4, 0x7c83eb41, 0x6186dbf9, 0xaada085c, 0x2c4e7af2, 0xe712a957,
	0x15921919, 0xdececabc, 0x585ab812, 0x93066bb7, 0x8e035b0f, 0x455f88aa,
	0xc3cbfa04, 0x089729a1, 0xf9c19b74, 0x329d48d1, 0xb4093a7f, 0x7f55e9da,
	0x6250d962, 0xa90c0ac7, 0x2f987869, 0xe4c4abcc
	},
	{
	0x00000000, 0xa6770bb4, 0x979f1129, 0x31e81a9d, 0xf44f2413, 0x52382fa7,
	0x63d0353a, 0xc5a73e8e, 0x33ef4e67, 0x959845d3, 0xa4705f4e, 0x020754fa,
	0xc7a06a74, 0x61d761c0, 0x503f7b5d, 0xf64870e9, 0x67de9cce, 0xc1a9977a,
	0xf0418de7, 0x56368653, 0x9391b8dd, 0x35e6b369, 0x040ea9f4, 0xa279a240,
	0x5431d2a9, 0xf246d91d, 0xc3aec380, 0x65d9c834, 0xa07ef6ba, 0x0609fd0e,
	0x37e1e793, 0x9196ec27, 0xcfbd399c, 0x69ca3228, 0x582228b5, 0xfe552301,
	0x3bf21d8f, 0x9d85163b, 0xac6d0ca6, 0x0a1a0712, 0xfc5277fb, 0x5a257c4f,
	0x6bcd66d2, 0xcdba6d66, 0x081d53e8, 0xae6a585c, 0x9f8242c1, 0x39f54975,
	0xa863a552, 0x0e14aee6, 0x3ffcb47b, 0x998bbfcf, 0x5c2c8141, 0xfa5b8af5,
	0xcbb39068, 0x6dc49bdc, 0x9b8ceb35, 0x3dfbe081, 0x0c13fa1c, 0xaa64f1a8,
	0x6fc3cf26, 0xc9b4c492, 0xf85cde0f, 0x5e2bd5bb, 0x440b7579, 0xe27c7ecd,
	0xd3946450, 0x75e36fe4, 0xb044516a, 0x16335ade, 0x27db4043, 0x81ac4bf7,
	0x77e43b1e, 0xd19330aa, 0xe07b2a37, 0x460c2183, 0x83ab1f0d, 0x25dc14b9,
	0x14340e24, 0xb2430590, 0x23d5e9b7, 0x85a2e203, 0xb44af89e, 0x123df32a,
	0xd79acda4, 0x71edc610, 0x4005dc8d, 0xe672d739, 0x103aa7d0, 0xb64dac64,
	0x87a5b6f9, 0x21d2bd4d, 0xe47583c3, 0x42028877, 0x73ea92ea, 0xd59d995e,
	0x8bb64ce5, 0x2dc14751, 0x1c295dcc, 0xba5e5678, 0x7ff968f6, 0xd98e6342,
	0xe86679df, 0x4e11726b, 0xb8590282, 0x1e2e0936, 0x2fc613ab, 0x89b1181f,
	0x4c162691, 0xea612d25, 0xdb8937b8, 0x7dfe3c0c, 0xec68d02b, 0x4a1fdb9f,
	0x7bf7c102, 0xdd80cab6, 0x1827f438, 0xbe50ff8c, 0x8fb8e511, 0x29cfeea5,
	0xdf879e4c, 0x79f095f8, 0x48188f65, 0xee6f84d1, 0x2bc8ba5f, 0x8dbfb1eb,
	0xbc57ab76, 0x1a20a0c2, 0x8816eaf2, 0x2e61e146, 0x1f89fbdb, 0xb9fef06f,
	0x7c59cee1, 0xda2ec555, 0xebc6dfc8, 0x4db1d47c, 0xbbf9a495, 0x1d8eaf21,
	0x2c66b5bc, 0x8a11be08, 0x4fb68086, 0xe9c18b32, 0xd82991af, 0x7e5e9a1b,
	0xefc8763c, 0x49bf7d88, 0x78576715, 0xde206ca1, 0x1b87522f, 0xbdf0599b,
	0x8c184306, 0x2a6f48b2, 0xdc27385b, 0x7a5033ef, 0x4bb82972, 0xedcf22c6,
	0x28681c48, 0x8e1f17fc, 0xbff70d61, 0x198006d5, 0x47abd36e, 0xe1dcd8da,
	0xd034c247, 0x7643c9f3, 0xb3e4f77d, 0x1593fcc9, 0x247be654, 0x820cede0,
	0x74449d09, 0xd23396bd, 0xe3db8c20, 0x45ac8794, 0x800bb91a, 0x267cb2ae,
	0x1794a833, 0xb1e3a387, 0x20754fa0, 0x86024414, 0xb7ea5e89, 0x119d553d,
	0xd43a6bb3, 0x724d6007, 0x43a57a9a, 0xe5d2712e, 0x139a01c7, 0xb5ed0a73,
	0x840510ee, 0x22721b5a, 0xe7d525d4, 0x41a22e60, 0x704a34fd, 0xd63d3f49,
	0xcc1d9f8b, 0x6a6a943f, 0x5b828ea2, 0xfdf58516, 0x3852bb98, 0x9e25b02c,
	0xafcdaab1, 0x09baa105, 0xfff2d1ec, 0x5985da58, 0x686dc0c5, 0xce1acb71,
	0x0bbdf5ff, 0xadcafe4b, 0x9c22e4d6, 0x3a55ef62, 0xabc30345, 0x0db408f1,
	0x3c5c126c, 0x9a2b19d8, 0x5f8c2756, 0xf9fb2ce2, 0xc813367f, 0x6e643dcb,
	0x982c4d22, 0x3e5b4696, 0x0fb35c0b, 0xa9c457bf, 0x6c636931, 0xca146285,
	0xfbfc7818, 0x5d8b73ac, 0x03a0a617, 0xa5d7ada3, 0x943fb73e, 0x3248bc8a,
	0xf7ef8204, 0x519889b0, 0x6070932d, 0xc6079899, 0x304fe870, 0x9638e3c4,
	0xa7d0f959, 0x01a7f2ed, 0xc400cc63, 0x6277c7d7, 0x539fdd4a, 0xf5e8d6fe,
	0x647e3ad9, 0xc209316d, 0xf3e12bf0, 0x55962044, 0x90311eca, 0x3646157e,
	0x07ae0fe3, 0xa1d90457, 0x579174be, 0xf1e67f0a, 0xc00e6597, 0x66796e23,
	0xa3de50ad, 0x05a95b19, 0x34414184, 0x92364a30
	},
	{
	0x00000000, 0xccaa009e, 0x4225077d, 0x8e8f07e3, 0x844a0efa, 0x48e00e64,
	0xc66f0987, 0x0ac50919, 0xd3e51bb5, 0x1f4f1b2b, 0x91c01cc8, 0x5d6a1c56,
	0x57af154f, 0x9b0515d1, 0x158a1232, 0xd92012ac, 0x7cbb312b, 0xb01131b5,
	0x3e9e3656, 0xf23436c8, 0xf8f13fd1, 0x345b3f4f, 0xbad438ac, 0x767e3832,
	0xaf5e2a9e, 0x63f42a00, 0xed7b2de3, 0x21d12d7d, 0x2b142464, 0xe7be24fa,
	0x69312319, 0xa59b2387, 0xf9766256, 0x35dc62c8, 0xbb53652b, 0x77f965b5,
	0x7d3c6cac, 0xb1966c32, 0x3f196bd1, 0xf3b36b4f, 0x2a9379e3, 0xe639797d,
	0x68b67e9e, 0xa41c7e00, 0xaed97719, 0x62737787, 0xecfc7064, 0x205670fa,
	0x85cd537d, 0x496753e3, 0xc7e85400, 0x0b42549e, 0x01875d87, 0xcd2d5d19,
	0x43a25afa, 0x8f085a64, 0x562848c8, 0x9a824856, 0x140d4fb5, 0xd8a74f2b,
	0xd2624632, 0x1ec846ac, 0x9047414f, 0x5ced41d1, 0x299dc2ed, 0xe537c273,
	0x6bb8c590, 0xa712c50e, 0xadd7cc17, 0x617dcc89, 0xeff2cb6a, 0x2358cbf4,
	0xfa78d958, 0x36d2d9c6, 0xb85dde25, 0x74f7debb, 0x7e32d7a2, 0xb298d73c,
	0x3c17d0df, 0xf0bdd041, 0x5526f3c6, 0x998cf358, 0x1703f4bb, 0xdba9f425,
	0xd16cfd3c, 0x1dc6fda2, 0x9349fa41, 0x5fe3fadf, 0x86c3e873, 0x4a69e8ed,
	0xc4e6ef0e, 0x084cef90, 0x0289e689, 0xce23e617, 0x40ace1f4, 0x8c06e16a,
	0xd0eba0bb, 0x1c41a025, 0x92cea7c6, 0x5e64a758, 0x54a1ae41, 0x980baedf,
	0x1684a93c, 0xda2ea9a2, 0x030ebb0e, 0xcfa4bb90, 0x412bbc73, 0x8d81bced,
	0x8744b5f4, 0x4beeb56a, 0xc561b289, 0x09cbb217, 0xac509190, 0x60fa910e,
	0xee7596ed, 0x22df9673, 0x281a9f6a, 0xe4b09ff4, 0x6a3f9817, 0xa6959889,
	0x7fb58a25, 0xb31f8abb, 0x3d908d58, 0xf13a8dc6, 0xfbff84df, 0x37558441,
	0xb9da83a2, 0x7570833c, 0x533b85da, 0x9f918544, 0x111e82a7, 0xddb48239,
	0xd7718b20, 0x1bdb8bbe, 0x95548c5d, 0x59fe8cc3, 0x80de9e6f, 0x4c749ef1,
	0xc2fb9912, 0x0e51998c, 0x04949095, 0xc83e900b, 0x46b197e8, 0x8a1b9776,
	0x2f80b4f1, 0xe32ab46f, 0x6da5b38c, 0xa10fb312, 0xabcaba0b, 0x6760ba95,
	0xe9efbd76, 0x2545bde8, 0xfc65af44, 0x30cfafda, 0xbe40a839, 0x72eaa8a7,
	0x782fa1be, 0xb485a120, 0x3a0aa6c3, 0xf6a0a65d, 0xaa4de78c, 0x66e7e712,
	0xe868e0f1, 0x24c2e06f, 0x2e07e976, 0xe2ade9e8, 0x6c22ee0b, 0xa088ee95,
	0x79a8fc39, 0xb502fca7, 0x3b8dfb44, 0xf727fbda, 0xfde2f2c3, 0x3148f25d,
	0xbfc7f5be, 0x736df520, 0xd6f6d6a7, 0x1a5cd639, 0x94d3d1da, 0x5879d144,
	0x52bcd85d, 0x9e16d8c3, 0x1099df20, 0xdc33dfbe, 0x0513cd12, 0xc9b9cd8c,
	0x4736ca6f, 0x8b9ccaf1, 0x8159c3e8, 0x4df3c376, 0xc37cc495, 0x0fd6c40b,
	0x7aa64737, 0xb60c47a9, 0x3883404a, 0xf42940d4, 0xfeec49cd, 0x32464953,
	0xbcc94eb0, 0x70634e2e, 0xa9435c82, 0x65e95c1c, 0xeb665bff, 0x27cc5b61,
	0x2d095278, 0xe1a352e6, 0x6f2c5505, 0xa386559b, 0x061d761c, 0xcab77682,
	0x44387161, 0x889271ff, 0x825778e6, 0x4efd7878, 0xc0727f9b, 0x0cd87f05,
	0xd5f86da9, 0x19526d37, 0x97dd6ad4, 0x5b776a4a, 0x51b26353, 0x9d1863cd,
	0x1397642e, 0xdf3d64b0, 0x83d02561, 0x4f7a25ff, 0xc1f5221c, 0x0d5f2282,
	0x079a2b9b, 0xcb302b05, 0x45bf2ce6, 0x89152c78, 0x50353ed4, 0x9c9f3e4a,
	0x121039a9, 0xdeba3937, 0xd47f302e, 0x18d530b0, 0x965a3753, 0x5af037cd,
	0xff6b144a, 0x33c114d4, 0xbd4e1337, 0x71e413a9, 0x7b211ab0, 0xb78b1a2e,
	0x39041dcd, 0xf5ae1d53, 0x2c8e0fff, 0xe0240f61, 0x6eab0882, 0xa201081c,
	0xa8c40105, 0x646e019b, 0xeae10678, 0x264b06e6
	}
};

/*
**  The table engine, on the inner (inverted) state
*/
static unsigned int	s_util$crc32_sw (
		unsigned int	a_crc,
	const	unsigned char *	a_p,
		size_t		a_len
			)
{
unsigned int	l_crc = a_crc;

	for ( ; a_len >= 8; a_p += 8, a_len -= 8 )
		{
		l_crc ^= (unsigned) a_p[0] | ((unsigned) a_p[1] << 8) | ((unsigned) a_p[2] << 16) | ((unsigned) a_p[3] << 24);

		l_crc = s_crc_tab8[7][ l_crc        & 0xFF]
		      ^ s_crc_tab8[6][(l_crc >>  8) & 0xFF]
		      ^ s_crc_tab8[5][(l_crc >> 16) & 0xFF]
		      ^ s_crc_tab8[4][(l_crc >> 24) & 0xFF]
		      ^ s_crc_tab8[3][ a_p[4] ]
		      ^ s_crc_tab8[2][ a_p[5] ]
		      ^ s_crc_tab8[1][ a_p[6] ]
		      ^ s_crc_tab8[0][ a_p[7] ];
		}

	while ( a_len-- )						/* Tail, classic byte-at-a-time */
		l_crc = s_crc_tab8[0][(l_crc ^ *a_p++) & 0xFF] ^ (l_crc >> 8);

	return	l_crc;
}


#if	defined(__x86_64__) && defined(__GNUC__) && !defined(_WIN32)
#include	<immintrin.h>

#define	UTIL$K_CLMUL_MIN	64			/* Shortest run the folding is worth for	*/

/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	The PCLMULQDQ engine of __util$crc32c(): folds 64 octets at a time in four 128-bit lanes, then 16 at a time,
**	reduces to 64 bits and Barrett-reduces to 32 (constants of the reflected polynomial 0xEDB88320).
**
**  FORMAL PARAMETERS:
**
**	a_crc	Inner (inverted) state
**	a_p	The data
**	a_len	Its length: at least UTIL$K_CLMUL_MIN, a multiple of 16
**
**  RETURN VALUE:
**	The inner state after the data.
**--
*/
__attribute__((target("pclmul,sse4.1")))
static unsigned int	s_util$crc32_clmul (
		unsigned int	a_crc,
	const	unsigned char *	a_p,
		size_t		a_len
			)
{
static const uint64_t	l_k1k2 [2] = { 0x0154442bd4ULL, 0x01c6e41596ULL },
			l_k3k4 [2] = { 0x01751997d0ULL, 0x00ccaa009eULL },
			l_k5k0 [2] = { 0x0163cd6124ULL, 0x0000000000ULL },
			l_poly [2] = { 0x01db710641ULL, 0x01f7011641ULL };
__m128i	x0, x1, x2, x3, x4, x5, x6, x7, x8, y5, y6, y7, y8;

	x1 = _mm_loadu_si128((const __m128i *) (a_p + 0x00));
	x2 = _mm_loadu_si128((const __m128i *) (a_p + 0x10));
	x3 = _mm_loadu_si128((const __m128i *) (a_p + 0x20));
	x4 = _mm_loadu_si128((const __m128i *) (a_p + 0x30));

	x1 = _mm_xor_si128(x1, _mm_cvtsi32_si128((int) a_crc));
	x0 = _mm_loadu_si128((const __m128i *) l_k1k2);

	a_p	+= 64;
	a_len	-= 64;

	/* Four lanes, 64 octets a step */
	while ( a_len >= 64 )
		{
		x5 = _mm_clmulepi64_si128(x1, x0, 0x00);
		x6 = _mm_clmulepi64_si128(x2, x0, 0x00);
		x7 = _mm_clmulepi64_si128(x3, x0, 0x00);
		x8 = _mm_clmulepi64_si128(x4, x0, 0x00);

		x1 = _mm_clmulepi64_si128(x1, x0, 0x11);
		x2 = _mm_clmulepi64_si128(x2, x0, 0x11);
		x3 = _mm_clmulepi64_si128(x3, x0, 0x11);
		x4 = _mm_clmulepi64_si128(x4, x0, 0x11);

		y5 = _mm_loadu_si128((const __m128i *) (a_p + 0x00));
		y6 = _mm_loadu_si128((const __m128i *) (a_p + 0x10));
		y7 = _mm_loadu_si128((const __m128i *) (a_p + 0x20));
		y8 = _mm_loadu_si128((const __m128i *) (a_p + 0x30));

		x1 = _mm_xor_si128(_mm_xor_si128(x1, x5), y5);
		x2 = _mm_xor_si128(_mm_xor_si128(x2, x6), y6);
		x3 = _mm_xor_si128(_mm_xor_si128(x3, x7), y7);
		x4 = _mm_xor_si128(_mm_xor_si128(x4, x8), y8);

		a_p	+= 64;
		a_len	-= 64;
		}

	/* The four lanes into one */
	x0 = _mm_loadu_si128((const __m128i *) l_k3k4);

	x5 = _mm_clmulepi64_si128(x1, x0, 0x00);
	x1 = _mm_clmulepi64_si128(x1, x0, 0x11);
	x1 = _mm_xor_si128(_mm_xor_si128(x1, x2), x5);

	x5 = _mm_clmulepi64_si128(x1, x0, 0x00);
	x1 = _mm_clmulepi64_si128(x1, x0, 0x11);
	x1 = _mm_xor_si128(_mm_xor_si128(x1, x3), x5);

	x5 = _mm_clmulepi64_si128(x1, x0, 0x00);
	x1 = _mm_clmulepi64_si128(x1, x0, 0x11);
	x1 = _mm_xor_si128(_mm_xor_si128(x1, x4), x5);

	/* One lane, 16 octets a step */
	while ( a_len >= 16 )
		{
		x2 = _mm_loadu_si128((const __m128i *) a_p);

		x5 = _mm_clmulepi64_si128(x1, x0, 0x00);
		x1 = _mm_clmulepi64_si128(x1, x0, 0x11);
		x1 = _mm_xor_si128(_mm_xor_si128(x1, x2), x5);

		a_p	+= 16;
		a_len	-= 16;
		}

	/* 128 -> 64 bits */
	x2 = _mm_clmulepi64_si128(x1, x0, 0x10);
	x3 = _mm_setr_epi32(~0, 0, ~0, 0);
	x1 = _mm_srli_si128(x1, 8);
	x1 = _mm_xor_si128(x1, x2);

	x0 = _mm_loadl_epi64((const __m128i *) l_k5k0);

	x2 = _mm_srli_si128(x1, 4);
	x1 = _mm_and_si128(x1, x3);
	x1 = _mm_clmulepi64_si128(x1, x0, 0x00);
	x1 = _mm_xor_si128(x1, x2);

	/* Barrett: 64 -> 32 bits */
	x0 = _mm_loadu_si128((const __m128i *) l_poly);

	x2 = _mm_and_si128(x1, x3);
	x2 = _mm_clmulepi64_si128(x2, x0, 0x10);
	x2 = _mm_and_si128(x2, x3);
	x2 = _mm_clmulepi64_si128(x2, x0, 0x00);
	x1 = _mm_xor_si128(x1, x2);

	return	(unsigned int) _mm_extract_epi32(x1, 1);
}
#endif	/* __x86_64__ */


#if	defined(__aarch64__) && defined(__GNUC__) && defined(__linux__)
#include	<arm_acle.h>
#include	<sys/auxv.h>

#ifndef	HWCAP_CRC32
#define	HWCAP_CRC32	(1 << 7)			/* <asm/hwcap.h> of arm64			*/
#endif

/*
**  The ARMv8 engine: crc32x eight octets a step, crc32b for the edges. The target
**  attribute lets the instructions be emitted whatever -march the library is built with;
**  they are executed only when AT_HWCAP says the processor has them.
*/
__attribute__((target("+crc")))
static unsigned int	s_util$crc32_arm (
		unsigned int	a_crc,
	const	unsigned char *	a_p,
		size_t		a_len
			)
{
unsigned int	l_crc = a_crc;
uint64_t	l_w;

	while ( a_len && ((uintptr_t) a_p & 7) )			/* Reach an 8-byte boundary first */
		{
		l_crc = __crc32b(l_crc, *a_p++);
		a_len--;
		}

	for ( ; a_len >= 8; a_p += 8, a_len -= 8 )
		{
		memcpy(&l_w, a_p, sizeof(l_w));
		l_crc = __crc32d(l_crc, l_w);
		}

	while ( a_len-- )
		l_crc = __crc32b(l_crc, *a_p++);

	return	l_crc;
}
#endif	/* __aarch64__ */


/*
**  Which engine this processor gets: decided on the first call. Two threads deciding at
**  once decide alike, so the race is a harmless one.
*/
static int	s_util$crc_engine = -1;

static int	s_util$crc_select (void)
{
const char *	l_env = getenv("STARLET_CRC32");
int		l_engine = UTIL$K_CRC_SW;

	if ( !l_env || (strcmp(l_env, "SOFTWARE") && strcmp(l_env, "software")) )
		{
#if	defined(__x86_64__) && defined(__GNUC__) && !defined(_WIN32)
		__builtin_cpu_init();

		if ( __builtin_cpu_supports("pclmul") && __builtin_cpu_supports("sse4.1") )
			l_engine = UTIL$K_CRC_CLMUL;
#elif	defined(__aarch64__) && defined(__GNUC__) && defined(__linux__)
		if ( getauxval(AT_HWCAP) & HWCAP_CRC32 )
			l_engine = UTIL$K_CRC_ARM;
#endif
		}

	__atomic_store_n(&s_util$crc_engine, l_engine, __ATOMIC_RELAXED);

	return	l_engine;
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Compute the standard IEEE 802.3 / zlib CRC-32 (reflected polynomial 0xEDB88320) of
**	a memory region, by the fastest engine the processor has. The result is the same on
**	every platform, engine and byte order; check value for "123456789" is 0xCBF43926.
**
**  FORMAL PARAMETERS:
**
**	a_crc		Initial value: 0 to start, or a previous result to continue
**	a_buf		Address of the data
**	a_buflen	Number of octets
**
**  IMPLICIT INPUTS:
**	STARLET_CRC32 of the environment, read on the first call.
**
**  RETURN VALUE:
**	The 32-bit checksum (this routine does not use the condition-value convention).
**--
*/
unsigned int	__util$crc32c (unsigned int a_crc, const void *a_buf, size_t a_buflen)
{
const unsigned char *l_p = (const unsigned char *) a_buf;
unsigned int	l_crc = a_crc ^ ~0U;
int		l_engine = __atomic_load_n(&s_util$crc_engine, __ATOMIC_RELAXED);

	if ( l_engine < 0 )
		l_engine = s_util$crc_select();

	switch ( l_engine )
		{
#if	defined(__x86_64__) && defined(__GNUC__) && !defined(_WIN32)
		case	UTIL$K_CRC_CLMUL:
			if ( a_buflen >= UTIL$K_CLMUL_MIN )
				{
				size_t	l_n = a_buflen & ~(size_t) 15;

				l_crc	  = s_util$crc32_clmul(l_crc, l_p, l_n);
				l_p	 += l_n;
				a_buflen -= l_n;
				}
			break;
#endif

#if	defined(__aarch64__) && defined(__GNUC__) && defined(__linux__)
		case	UTIL$K_CRC_ARM:
			return	s_util$crc32_arm(l_crc, l_p, a_buflen) ^ ~0U;
#endif
		}

	return	s_util$crc32_sw(l_crc, l_p, a_buflen) ^ ~0U;
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Locate the first occurrence in the counted region <s1> of the counted
**	sequence <s2>, without relying on NUL termination. Both operands may
**	contain embedded NUL octets.
**
**  FORMAL PARAMETERS:
**
**	s1	Address of the region to search
**	s1len	Length of the region
**	s2	Address of the pattern
**	s2len	Length of the pattern
**
**  IMPLICIT INPUTS/OUTPUTS:
**	NONE.
**
**  RETURN VALUE:
**	Address of the first occurrence, or NULL if not found.
**--
*/
char *	__util$strstr
			(
		char	* s1,
		size_t	s1len,
		char	* s2,
		size_t	s2len
			)
{
char	*p1, *p2;
size_t	p1len, cmplen;

	/*
	 * Sanity check ... before any arithmetic on the arguments: s2 + 1 with s2 = NULL is undefined
	 * behaviour (the UBSan of Clang reports "applying non-zero offset to null pointer").
	 */
	if ( !s1 || !s2 || !s1len || !s2len )
		return	NULL;

	if ( s1len < s2len )
		return	NULL;

	p1 = s1;
	p2 = s2 + 1;
	p1len = s1len;
	cmplen = s2len - 1;

	/*
	 * Special check for single-byte substring
	 */
	if ( !cmplen )
		return	memchr(s1, *s2, s1len);

	/*
	**  Find the first character of s2 in the remaining string.  If it is
	**  found, compare the rest of s2.
	*/
	while ( p1len && (p1 = memchr(p1, *s2, p1len)) )
		{
		/*
		 * Is the rest of the p1 is more then length of the s2 ?
		 * No ?! Stop comparing ,  return the NULL pointer.
		 */
		if ( (s1len - (p1 - s1)) < cmplen )
			return	(NULL);

		if ( !memcmp(p1 + 1,  p2, cmplen) )
			return	(p1);

		p1++;
		p1len = s1len - (p1 - s1);
		};


	/*
	**  No match.  Return the NULL pointer.
	*/
	return((char *) NULL);
}



/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Write a printf-formatted line to the log destination WITHOUT the
**	timestamp/severity prefix - for banners, tables and similar output.
**
**  FORMAL PARAMETERS:
**
**	fmt	printf-style format string
**	...	Format arguments
**
**  IMPLICIT INPUTS/OUTPUTS:
**	Writes to the current log destination.
**
**  RETURN VALUE:
**	A status code.
**--
*/
unsigned	__util$out
			(
		char *	fmt,
			...
			)

{
va_list arglist;
char	out[1024];		/* no initializer: vsnprintf() fills it, the record is <olen> octets, no NUL needed */
int	olen = 0;

	va_start (arglist, fmt);
	olen += vsnprintf(out, sizeof(out) - 1, fmt, arglist);
	va_end (arglist);

	/* vsnprintf() returns the length it WOULD have written - clamp before appending; it wrote sizeof(out) - 2 octets at most
	** and its NUL after them (the NUL went into the log up to 1.9.11); a cut line is marked */
	olen = s_util$cutmark(out, olen, (int) sizeof(out) - 2);

	/* Add <LF> at end of record*/
	out[olen++] = '\n';

	/* Write to file and flush buffer depending on severity level */
	s_util$lograw (out, olen);

	return	STS$K_SUCCESS;
}











/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Encode octets into base64 (RFC 4648), padded with '=' to a multiple of four.  A NUL is appended when the
**	buffer has room, but it is not part of the length.
**
**  FORMAL PARAMETERS:
**
**	a_src		An address of the octets to encode
**	a_srclen	A number of octets to encode
**	a_dst		An address of the output buffer
**	a_dstsz		A size of the output buffer, octets
**	a_dstlen	An address to accept the length of the encoded text - set even when the buffer is too small
**
**  IMPLICIT INPUTS/OUTPUTS:
**	NONE
**
**  RETURN VALUE:
**	STS$K_SUCCESS, or STS$K_ERROR on a bad argument or a buffer too small.
**--
*/
int	__util$base64	(
		void	*	a_src,
		int		a_srclen,
		void	*	a_dst,
		int		a_dstsz,
		int	*	a_dstlen
			)
{
static const char s_b64 [] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const unsigned char *l_in = (const unsigned char *) a_src;
char	*l_out = (char *) a_dst;
int	l_i, l_need, l_rest;
unsigned l_b0, l_b1, l_b2;

	if ( !a_dstlen )
		return	STS$K_ERROR;

	*a_dstlen = 0;

	if ( (a_srclen < 0) || (a_dstsz < 0) || (!a_src && a_srclen) || (!a_dst && a_dstsz) )
		return	STS$K_ERROR;

	/* Four characters for every three octets, the last group padded up. */
	l_need = 4 * ((a_srclen + 2) / 3);
	*a_dstlen = l_need;

	if ( l_need > a_dstsz )
		return	STS$K_ERROR;

	for ( l_i = 0; l_i + 2 < a_srclen; l_i += 3 )
		{
		l_b0 = l_in[l_i];
		l_b1 = l_in[l_i + 1];
		l_b2 = l_in[l_i + 2];

		*(l_out++) = s_b64[ l_b0 >> 2 ];
		*(l_out++) = s_b64[ ((l_b0 & 0x03) << 4) | (l_b1 >> 4) ];
		*(l_out++) = s_b64[ ((l_b1 & 0x0f) << 2) | (l_b2 >> 6) ];
		*(l_out++) = s_b64[ l_b2 & 0x3f ];
		}

	/* The tail: one octet gives two characters and "==", two give three and "=". */
	if ( (l_rest = a_srclen - l_i) == 1 )
		{
		l_b0 = l_in[l_i];

		*(l_out++) = s_b64[ l_b0 >> 2 ];
		*(l_out++) = s_b64[ (l_b0 & 0x03) << 4 ];
		*(l_out++) = '=';
		*(l_out++) = '=';
		}
	else if ( l_rest == 2 )
		{
		l_b0 = l_in[l_i];
		l_b1 = l_in[l_i + 1];

		*(l_out++) = s_b64[ l_b0 >> 2 ];
		*(l_out++) = s_b64[ ((l_b0 & 0x03) << 4) | (l_b1 >> 4) ];
		*(l_out++) = s_b64[ (l_b1 & 0x0f) << 2 ];
		*(l_out++) = '=';
		}

	if ( l_need < a_dstsz )				/* The courtesy NUL, when there is room */
		*l_out = '\0';

	return	STS$K_SUCCESS;
}


/*
**++
**  FUNCTIONAL DESCRIPTION:
**
**	Decode base64 text (RFC 4648).  The '=' padding may be absent.  Strict: a character outside the alphabet
**	(white space too), a '=' anywhere but at the end, more than two of them, or a trailing single character is an error.
**
**  FORMAL PARAMETERS:
**
**	a_src		An address of the text to decode
**	a_srclen	A length of the text, characters
**	a_dst		An address of the output buffer
**	a_dstsz		A size of the output buffer, octets
**	a_dstlen	An address to accept the number of octets decoded - set even when the buffer is too small
**
**  IMPLICIT INPUTS/OUTPUTS:
**	NONE
**
**  RETURN VALUE:
**	STS$K_SUCCESS, or STS$K_ERROR on a bad argument, malformed text or a buffer too small.
**--
*/
int	__util$unbase64	(
		void	*	a_src,
		int		a_srclen,
		void	*	a_dst,
		int		a_dstsz,
		int	*	a_dstlen
			)
{
	/* The alphabet mapped back to sextets; 0xFF marks an octet that is not in it. */
static const unsigned char s_unb64 [256] = {
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,  62,0xFF,0xFF,0xFF,  63,
	  52,  53,  54,  55,  56,  57,  58,  59,  60,  61,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,   0,   1,   2,   3,   4,   5,   6,   7,   8,   9,  10,  11,  12,  13,  14,
	  15,  16,  17,  18,  19,  20,  21,  22,  23,  24,  25,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,  26,  27,  28,  29,  30,  31,  32,  33,  34,  35,  36,  37,  38,  39,  40,
	  41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  51,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	};
const unsigned char *l_in = (const unsigned char *) a_src;
unsigned char *l_out = (unsigned char *) a_dst;
int	l_i, l_n, l_pad = 0, l_rest, l_need, l_bits = 0;
unsigned l_acc = 0, l_v;

	if ( !a_dstlen )
		return	STS$K_ERROR;

	*a_dstlen = 0;

	if ( (a_srclen < 0) || (a_dstsz < 0) || (!a_src && a_srclen) || (!a_dst && a_dstsz) )
		return	STS$K_ERROR;

	/* Strip up to two '=' off the end; those are the only ones allowed. */
	for ( l_n = a_srclen; l_n && (l_pad < 2) && (l_in[l_n - 1] == '='); l_n--)
		l_pad++;

	/* A trailing group of one character carries no whole octet, and the
	 * padding, when present, has to complete the last group exactly. */
	if ( ((l_rest = l_n % 4) == 1) || (l_pad && ((l_rest + l_pad) != 4)) )
		return	STS$K_ERROR;

	l_need = 3 * (l_n / 4) + (l_rest ? l_rest - 1 : 0);
	*a_dstlen = l_need;

	if ( l_need > a_dstsz )
		return	STS$K_ERROR;

	/* Six bits in, eight bits out whenever there are enough of them; the
	 * one to four bits left over at the end of a partial group are dropped. */
	for ( l_i = 0; l_i < l_n; l_i++ )
		{
		if ( (l_v = s_unb64[ l_in[l_i] ]) == 0xFF )
			return	STS$K_ERROR;

		l_acc = (l_acc << 6) | l_v;
		l_bits += 6;

		if ( l_bits >= 8 )
			{
			l_bits -= 8;
			*(l_out++) = (unsigned char) (l_acc >> l_bits);
			}
		}

	return	STS$K_SUCCESS;
}


#ifdef	__MAIN_FOR_DEBUG__

/* __MAIN_FOR_DEBUG__ demo harness, not part of the API: parse the command line with __util$getparams(), print with __util$showparams() */
int	main (int argc, char *argv[])
{
ASC	l_logfspec = {0}, l_confspec = {0}, l_settings = {0};
int	l_trace, l_logsize;


const OPTS l_optstbl [] =					/* General CLI options		*/
	{
		{$ASCINI("config"),	&l_confspec, ASC$K_SZ,		OPTS$K_CONF},
		{$ASCINI("trace"),	&l_trace, 0,			OPTS$K_OPT},
		{$ASCINI("logfile"),	&l_logfspec, ASC$K_SZ,		OPTS$K_STR},
		{$ASCINI("logsize"),	&l_logsize, 0,			OPTS$K_INT},
		{$ASCINI("settings"),	&l_settings,  ASC$K_SZ,		OPTS$K_STR},

		OPTS_NULL
	};



	__util$getparams(argc, argv, l_optstbl);
	__util$showparams(l_optstbl);
}
#endif	/* __MAIN_FOR_DEBUG__ */



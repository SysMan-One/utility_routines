#
#	The compile-time check of the scanner's typed destination wrappers (ctest scan_fao_types).
#
#	cmake -DCC=<compiler> [-DCFLAGS="<flags>"] -DSRC=tests/test_scan_fao_types.c -DINC=<source dir>
#		-P check_compile_fail.cmake
#
#	CFLAGS: the build's C flags (CMAKE_C_FLAGS and those of the build type, ...) as one string; they go first
#	on every compile below, so the check runs in the build's mode (-m32: the 32-bit wrappers), and a mode that
#	does not compile here fails step 1 instead of passing step 2.  The options of the check come after them:
#	-Wno-error drops a -Werror of the build (an unused variable of a wrong case is no verdict), the
#	-Werror=incompatible-pointer-types after it still holds.
#	1. SRC with the right pointer types must compile - so step 2 cannot pass on a broken include.
#	2. SRC with -DSCAN_WRONG_TYPE (one wrong pointer type per wrapper kind) must NOT compile, and the
#	   diagnostic must be about the pointer type, not some other error.
#	3. (1.9.1) The 1.9.0 program declarations and a capacity outside 1..65535 must NOT compile, each with
#	   its own diagnostic; the capacity also in C99, where the check is an enumerator divided by zero.
#	-Werror=incompatible-pointer-types makes it an error on the compilers where it is a warning
#	(GCC before 14, Clang); GCC 14 and later refuse it by default.
#
cmake_minimum_required(VERSION 3.10)

separate_arguments (UFLAGS NATIVE_COMMAND "${CFLAGS}")
string (REPLACE ";" " " l_shown "${UFLAGS}")
message (STATUS "Compiler: ${CC}, the build's flags: ${l_shown}")

set (FLAGS ${UFLAGS} -Wno-error -std=gnu11 -fsyntax-only -Werror=incompatible-pointer-types -I${INC})

execute_process (COMMAND ${CC} ${FLAGS} ${SRC}
	RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if (NOT rc EQUAL 0)
	message (FATAL_ERROR "The right destination types do not compile:\n${out}${err}")
endif()

foreach (kind U8 U16 U32 U64 S8 S16 S32 S64 ASCP CHARP SIZEP DSCP)
	execute_process (COMMAND ${CC} ${FLAGS} -DSCAN_WRONG_TYPE=1 -DSCAN_KIND_${kind}=1 ${SRC}
		RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
	if (rc EQUAL 0)
		message (FATAL_ERROR "A wrong destination type for the ${kind} wrapper compiled")
	endif()
	if (NOT err MATCHES "incompatible[ -]pointer[ -]type")
		message (FATAL_ERROR "The ${kind} wrapper failed, but not on the pointer type:\n${err}")
	endif()
	message (STATUS "${kind}: a wrong pointer type is refused")
endforeach()

# 1.9.1: the program declarations. Each kind with the words its diagnostic must have.
set (PROG_KINDS "PROG190|PROG_was_replaced_in_StarLet_1_9_1" "PROGTAG|storage size|incomplete type|has incomplete"
	"CAPBIG|capacity must be 1 to 65535" "CAP0|capacity must be 1 to 65535" "INITBIG|negative|size of array")
foreach (pair ${PROG_KINDS})
	string (REPLACE "|" ";" parts "${pair}")
	list (GET parts 0 kind)
	list (REMOVE_AT parts 0)
	string (REPLACE ";" "|" want "${parts}")
	execute_process (COMMAND ${CC} ${FLAGS} -DSCAN_WRONG_TYPE=1 -DSCAN_KIND_${kind}=1 ${SRC}
		RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
	if (rc EQUAL 0)
		message (FATAL_ERROR "The program declaration ${kind} compiled")
	endif()
	if (NOT err MATCHES "${want}")
		message (FATAL_ERROR "The program declaration ${kind} failed, but not as expected (${want}):\n${err}")
	endif()
	message (STATUS "${kind}: refused at compile time")
endforeach()

# The same capacity check without _Static_assert (C99: the enumerator divided by zero of SCAN_PROG_CHECK)
execute_process (COMMAND ${CC} ${UFLAGS} -Wno-error -std=gnu99 -fsyntax-only -I${INC} -DSCAN_WRONG_TYPE=1 -DSCAN_KIND_CAPBIG=1 ${SRC}
	RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if (rc EQUAL 0 OR NOT err MATCHES "division by zero|not an integer constant|negative|size of array")
	message (FATAL_ERROR "C99: a capacity of 70000 compiled, or failed otherwise:\n${err}")
endif()
message (STATUS "CAPBIG (C99): refused at compile time")

#
#	The compile-time check of $MIN, $MAX and $RANGE (ctest minmax_types, StarLet 1.9.2).
#
#	cmake -DCC=<C compiler> [-DCXX=<C++ compiler>] -DSRC=tests/test_minmax_types.c -DINC=<source dir> -P check_minmax_types.cmake
#
#	1. SRC with integer operands must compile under -Wall -Wextra -Werror, as C (gnu11) and, with CXX, as
#	   C++98, C++11 and C++17; and under -Wconversion -Wsign-conversion no warning may point into SRC
#	   (-ftrack-macro-expansion=0 puts a warning of the macros at their use; the header has warnings of its
#	   own under these two, in other routines, older than 1.9.2).
#	2. With -DMM_KIND_DOUBLE / PTR / INT128 (and ENUMCLASS in C++11, C++17) it must NOT compile, and the
#	   diagnostic must be the one of __UTIL$INTCHK: "|" refused, or its negative array size - not another error.
#	   INT128 only where the compiler knows __int128 (__SIZEOF_INT128__).
#
cmake_minimum_required(VERSION 3.10)

set (LANGS "${CC}|-std=gnu11|-xc")
if (CXX)
	list (APPEND LANGS "${CXX}|-std=c++98|-xc++" "${CXX}|-std=c++11|-xc++" "${CXX}|-std=c++17|-xc++")
else()
	message (STATUS "No C++ compiler found: the C++ checks are skipped")
endif()

foreach (lang ${LANGS})
	string (REPLACE "|" ";" parts "${lang}")
	list (GET parts 0 comp)
	list (GET parts 1 std)
	list (GET parts 2 x)
	set (FLAGS ${x} ${std} -fsyntax-only -Wall -Wextra -Werror -I${INC})

	execute_process (COMMAND ${comp} ${FLAGS} ${SRC} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
	if (NOT rc EQUAL 0)
		message (FATAL_ERROR "Integer operands do not compile cleanly (${std}):\n${out}${err}")
	endif()

	# -ftrack-macro-expansion=0 is GCC's; Clang refuses it (and puts a warning of a macro body in the header
	# anyway, the use only in an "expanded from" note, which the match below does not take)
	set (TRACK "")
	execute_process (COMMAND ${comp} ${x} ${std} -fsyntax-only -ftrack-macro-expansion=0 -I${INC} ${SRC}
		RESULT_VARIABLE rc OUTPUT_QUIET ERROR_QUIET)
	if (rc EQUAL 0)
		set (TRACK -ftrack-macro-expansion=0)
	endif()

	execute_process (COMMAND ${comp} ${x} ${std} -fsyntax-only -Wall -Wextra -Wconversion -Wsign-conversion
		${TRACK} -I${INC} ${SRC} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
	if (NOT rc EQUAL 0 OR err MATCHES "test_minmax_types\\.c:[0-9]+:[0-9]+: warning")
		message (FATAL_ERROR "The macros warn under -Wconversion -Wsign-conversion (${std}):\n${err}")
	endif()

	execute_process (COMMAND ${comp} ${x} ${std} -dM -E -o - ${SRC} -I${INC} OUTPUT_VARIABLE defs ERROR_QUIET)
	set (KINDS DOUBLE PTR)
	if (defs MATCHES "__SIZEOF_INT128__")
		list (APPEND KINDS INT128)
	endif()
	if (NOT std STREQUAL "-std=gnu11" AND NOT std STREQUAL "-std=c++98")
		list (APPEND KINDS ENUMCLASS)
	endif()
	foreach (kind ${KINDS})
		execute_process (COMMAND ${comp} ${FLAGS} -DMM_KIND_${kind}=1 ${SRC} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
		if (rc EQUAL 0)
			message (FATAL_ERROR "A ${kind} operand compiled (${std})")
		endif()
		if (NOT err MATCHES "invalid operands|operator\\||negative|narrowing")
			message (FATAL_ERROR "A ${kind} operand was refused, but not by __UTIL$INTCHK (${std}):\n${err}")
		endif()
		message (STATUS "${std}: a ${kind} operand is refused")
	endforeach()
endforeach()

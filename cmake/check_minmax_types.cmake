#
#	The compile-time check of $MIN, $MAX and $RANGE (ctest minmax_types, StarLet 1.9.2).
#
#	cmake -DCC=<C compiler> [-DCFLAGS="<flags>"] [-DCXX=<C++ compiler>] [-DCXXFLAGS="<flags>"]
#		-DSRC=tests/test_minmax_types.c -DINC=<source dir> -P check_minmax_types.cmake
#
#	CFLAGS, CXXFLAGS: the build's flags for C and C++ (CMAKE_C_FLAGS / CMAKE_CXX_FLAGS and those of the build
#	type, ...) as one string each (TheWorks 48-96); they go first on every compile of their language, also on
#	the probes (__int128 is not there under -m32), so the check runs in the build's mode and a mode that does
#	not compile here fails step 1.  The options of the check come after them (-Wno-error before the
#	-Wconversion run, which must not fail on a -Werror of the build).
#	1. SRC with integer operands must compile under -Wall -Wextra -Werror, as C (gnu11) and, with CXX, as
#	   C++98, C++11 and C++17; and under -Wconversion -Wsign-conversion no warning may point into SRC
#	   (-ftrack-macro-expansion=0 puts a warning of the macros at their use; the header has warnings of its
#	   own under these two, in other routines, older than 1.9.2).
#	2. With -DMM_KIND_DOUBLE / PTR / INT128 (and ENUMCLASS in C++11, C++17) it must NOT compile, and the
#	   diagnostic must be the one of __UTIL$INTCHK: "|" refused, or its negative array size - not another error.
#	   INT128 only where the compiler knows __int128 (__SIZEOF_INT128__).
#
cmake_minimum_required(VERSION 3.10)

separate_arguments (C_UFLAGS NATIVE_COMMAND "${CFLAGS}")
separate_arguments (CXX_UFLAGS NATIVE_COMMAND "${CXXFLAGS}")
string (REPLACE ";" " " l_shown "${C_UFLAGS}")
message (STATUS "C compiler: ${CC}, the build's flags: ${l_shown}")

set (LANGS "${CC}|-std=gnu11|-xc|C")
if (CXX)
	string (REPLACE ";" " " l_shown "${CXX_UFLAGS}")
	message (STATUS "C++ compiler: ${CXX}, the build's flags: ${l_shown}")
	list (APPEND LANGS "${CXX}|-std=c++98|-xc++|CXX" "${CXX}|-std=c++11|-xc++|CXX" "${CXX}|-std=c++17|-xc++|CXX")
else()
	message (STATUS "No C++ compiler found: the C++ checks are skipped")
endif()

foreach (lang ${LANGS})
	string (REPLACE "|" ";" parts "${lang}")
	list (GET parts 0 comp)
	list (GET parts 1 std)
	list (GET parts 2 x)
	list (GET parts 3 l_lang)
	set (UFLAGS ${${l_lang}_UFLAGS})
	set (FLAGS ${x} ${UFLAGS} ${std} -fsyntax-only -Wall -Wextra -Werror -I${INC})

	execute_process (COMMAND ${comp} ${FLAGS} ${SRC} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
	if (NOT rc EQUAL 0)
		message (FATAL_ERROR "Integer operands do not compile cleanly (${std}):\n${out}${err}")
	endif()

	# -ftrack-macro-expansion=0 is GCC's; Clang refuses it (and puts a warning of a macro body in the header
	# anyway, the use only in an "expanded from" note, which the match below does not take)
	set (TRACK "")
	execute_process (COMMAND ${comp} ${x} ${UFLAGS} -Wno-error ${std} -fsyntax-only -ftrack-macro-expansion=0 -I${INC} ${SRC}
		RESULT_VARIABLE rc OUTPUT_QUIET ERROR_QUIET)
	if (rc EQUAL 0)
		set (TRACK -ftrack-macro-expansion=0)
	endif()

	execute_process (COMMAND ${comp} ${x} ${UFLAGS} -Wno-error ${std} -fsyntax-only -Wall -Wextra -Wconversion -Wsign-conversion
		${TRACK} -I${INC} ${SRC} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
	if (NOT rc EQUAL 0 OR err MATCHES "test_minmax_types\\.c:[0-9]+:[0-9]+: warning")
		message (FATAL_ERROR "The macros warn under -Wconversion -Wsign-conversion (${std}):\n${err}")
	endif()

	execute_process (COMMAND ${comp} ${x} ${UFLAGS} ${std} -dM -E -o - ${SRC} -I${INC} OUTPUT_VARIABLE defs ERROR_QUIET)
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

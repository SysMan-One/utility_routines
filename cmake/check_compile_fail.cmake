#
#	The compile-time check of the scanner's typed destination wrappers (ctest scan_fao_types).
#
#	cmake -DCC=<compiler> -DSRC=tests/test_scan_fao_types.c -DINC=<source dir> -P check_compile_fail.cmake
#
#	1. SRC with the right pointer types must compile - so step 2 cannot pass on a broken include.
#	2. SRC with -DSCAN_WRONG_TYPE (one wrong pointer type per wrapper kind) must NOT compile, and the
#	   diagnostic must be about the pointer type, not some other error.
#	-Werror=incompatible-pointer-types makes it an error on the compilers where it is a warning
#	(GCC before 14, Clang); GCC 14 and later refuse it by default.
#
cmake_minimum_required(VERSION 3.10)

set (FLAGS -std=gnu11 -fsyntax-only -Werror=incompatible-pointer-types -I${INC})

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

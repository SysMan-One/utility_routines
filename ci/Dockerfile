#
#	The images the Compilers workflow (.github/workflows/compilers.yml) runs its Linux jobs in, so that a run
#	does not install a toolchain from the Ubuntu mirror each time (an "apt-get install" of the mirror failed
#	more than one job of a run).  Built and pushed to ghcr.io by .github/workflows/ci-image.yml when this file
#	changes, once a week and by hand.  A target per image:
#
#	native		gcc 13 and 14, clang 16 and 18 with their sanitizer runtimes, gcc-multilib (-m32)
#	cross		the cross compilers of the qemu-user jobs and qemu-user (gcc-multilib conflicts with them)
#	debian12	Debian 12 with its GCC 12 (the compiler of TTR-RTR)
#
#	docker build --target native -t starlet-ci-native ci
#
FROM ubuntu:24.04 AS native
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
	ca-certificates git make cmake ninja-build file \
	gcc-13 gcc-14 gcc g++ gcc-multilib \
	clang-16 libclang-rt-16-dev clang-18 libclang-rt-18-dev \
 && rm -rf /var/lib/apt/lists/*

FROM ubuntu:24.04 AS cross
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
	ca-certificates git make cmake file qemu-user \
	gcc-arm-linux-gnueabihf      libc6-dev-armhf-cross \
	gcc-mipsel-linux-gnu         libc6-dev-mipsel-cross \
	gcc-mips-linux-gnu           libc6-dev-mips-cross \
	gcc-mips64el-linux-gnuabi64  libc6-dev-mips64el-cross \
	gcc-riscv64-linux-gnu        libc6-dev-riscv64-cross \
	gcc-powerpc64le-linux-gnu    libc6-dev-ppc64el-cross \
 && rm -rf /var/lib/apt/lists/*

FROM debian:12 AS debian12
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
 && apt-get install -y --no-install-recommends ca-certificates git gcc libc6-dev make cmake \
 && rm -rf /var/lib/apt/lists/*

# LVB
#
# (c) Copyright 2003-2012 by Daniel Barker.
# (c) Copyright 2013, 2014 by Daniel Barker and Maximilian Strobl.
# (c) Copyright 2014 by Daniel Barker, Miguel Pinheiro and Maximilian Strobl.
# (c) Copyright 2015 by Daniel Barker, Miguel Pinheiro, Maximilian Strobl
# and Chris Wood.
# (c) Copyright 2019 by Daniel Barker, Miguel Pinheiro, Joseph Guscott,
# Fernando Guntoro, Maximilian Strobl and Chris Wood.
# (c) Copyright 2022 by Joseph Guscott, Daniel Barker, Miguel Pinheiro,
# Chang Sik Kim, Fernando Guntoro, Maximilian Strobl, Chris Wood
# and Martyn Winn.
# (c) Copyright 2023 by Joseph Guscott and Daniel Barker.
# (c) Copyright 2022 by Joseph Guscott and Daniel Barker.
# (c) Copyright 2023 by Joseph Guscott and Daniel Barker.
#
# All rights reserved.
#
# Redistribution and use in source and binary forms, with or without
# modification, are permitted provided that the following conditions are met:
#
# 1. Redistributions of source code must retain the above copyright notice,
# this list of conditions and the following disclaimer.
#
# 2. Redistributions in binary form must reproduce the above copyright notice,
# this list of conditions and the following disclaimer in the documentation
# and/or other materials provided with the distribution.
#
# 3. Neither the name of the copyright holder nor the names of its contributors
# may be used to endorse or promote products derived from this software without
# specific prior written permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
# AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
# IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
# ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
# LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
# CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
# SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
# INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
# CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
# ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
# POSSIBILITY OF SUCH DAMAGE.

# Makefile - makefile for LVB

# Requires GNU make
# Requires Perl for the test suite and pod2html for documentation targets.
#
# Source and header edits trigger incremental rebuilds.
# Run make clean before switching compilers or build flags.
#
# On Intel macOS, install GCC with Homebrew first: brew install gcc
# On Linux, the default compiler is g++.
#
# Build with make, run the legacy suite with make test,
# and run the GoogleTest suite with make test-gtest.
# Set CXX to select a different compiler.
#
# Directories
TEST_DIR = ./test/src
DOCS_PROG_DIR = ./docs_programmer
LVB_SRC_DIR = ./src
#LVB_READ_FILE_DIR = ./LVB_READ_FILES/src

### define compilers and compiler options
ifneq ($(filter default undefined,$(origin CXX)),)
ifeq ($(shell uname -s),Darwin)
GCC_PREFIX := $(shell brew --prefix gcc 2>/dev/null)
HOMEBREW_CXX := $(firstword $(wildcard $(addsuffix /bin/g++-[0-9]*,$(GCC_PREFIX))))
CXX = $(or $(HOMEBREW_CXX),$(error Install Homebrew GCC with 'brew install gcc' or set CXX to an OpenMP-capable C++ compiler))
else
CXX = g++
endif
endif
CXXFLAGS ?= -O3
OPENMP_FLAGS ?= -fopenmp
LVB_CXXFLAGS = -std=c++11 $(OPENMP_FLAGS)
AR ?= ar

# System-dependent macros for Linux and macOS
LM = -lm
RANLIB = ranlib
EXE =
OBJ = o
LIB_EXT = a

# The legacy .c sources also use C++ headers and types.
%.$(OBJ) : %.c Makefile
	$(CXX) $(CPPFLAGS) $(CFLAGS) $(CXXFLAGS) $(LVB_CXXFLAGS) -MMD -MP -x c++ -c $< -o $@

%.$(OBJ) : %.cpp Makefile
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LVB_CXXFLAGS) -MMD -MP -c $< -o $@

# LVB library
LVB_LIB = libLVB.$(LIB_EXT)
LIBS += $(LVB_LIB)
LVB_PROG = lvb$(EXE)

# Object files that will go into the LVB library

# C files

LVB_LIB_OBJS = $(LVB_SRC_DIR)/Admin.$(OBJ) \
               $(LVB_SRC_DIR)/Cleanup.$(OBJ) \
			   $(LVB_SRC_DIR)/Clock.$(OBJ) \
               $(LVB_SRC_DIR)/DataOperations.$(OBJ) \
               $(LVB_SRC_DIR)/Error.$(OBJ) \
               $(LVB_SRC_DIR)/FileOperations.$(OBJ) \
			   $(LVB_SRC_DIR)/LogFile.$(OBJ) \
               $(LVB_SRC_DIR)/MemoryOperations.$(OBJ) \
               $(LVB_SRC_DIR)/MyMaths.$(OBJ) \
               $(LVB_SRC_DIR)/RandomNumberGenerator.$(OBJ) \
               $(LVB_SRC_DIR)/TreeEvaluation.$(OBJ) \
			   $(LVB_SRC_DIR)/SearchParameters.$(OBJ) \
               $(LVB_SRC_DIR)/Solve.$(OBJ) \
               $(LVB_SRC_DIR)/Sops.$(OBJ) \
			   $(LVB_SRC_DIR)/StartingTemperature.$(OBJ) \
			   $(LVB_SRC_DIR)/Treestack.$(OBJ) \
               $(LVB_SRC_DIR)/TreeOperations.$(OBJ) \
               $(LVB_SRC_DIR)/Wrapper.$(OBJ)

# C++ files

LVB_READ_FILE_OBJS = 	$(LVB_SRC_DIR)/CommandLineParser.$(OBJ) \
						$(LVB_SRC_DIR)/Hash.$(OBJ) \
						$(LVB_SRC_DIR)/MSAInput.$(OBJ) \
						$(LVB_SRC_DIR)/Print.$(OBJ) \
						$(LVB_SRC_DIR)/Verbose.$(OBJ)
						

# Object files that are used directly and will not go into the library

LVB_PROG_OBJS = $(LVB_SRC_DIR)/Main.$(OBJ)
LVB_DEPS = $(LVB_LIB_OBJS:.$(OBJ)=.d) $(LVB_READ_FILE_OBJS:.$(OBJ)=.d) $(LVB_PROG_OBJS:.$(OBJ)=.d)

# GoogleTest is built from source with the same compiler as LVB.
GTEST_VERSION := 1.17.0
GTEST_SHA256 := 65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
GTEST_URL := https://codeload.github.com/google/googletest/tar.gz/refs/tags/v$(GTEST_VERSION)
GTEST_BUILD_DIR := tests/.build
GTEST_RELEASE_DIR := $(GTEST_BUILD_DIR)/googletest-$(GTEST_VERSION)
GTEST_SRC_DIR := $(GTEST_RELEASE_DIR)/googletest
GTEST_CXXFLAGS := -std=c++17 -pthread
GTEST_OBJS := $(addprefix $(GTEST_BUILD_DIR)/,gtest-all.o gtest_main.o)
GTEST_LEVELS := unit integration e2e
GTEST_SRCS := $(wildcard $(addprefix tests/,$(addsuffix /*_test.cpp,$(GTEST_LEVELS))))
GTEST_TEST_OBJS := $(patsubst tests/%.cpp,$(GTEST_BUILD_DIR)/%.o,$(GTEST_SRCS))
GTEST_PROG := $(GTEST_BUILD_DIR)/lvb_tests
GTEST_MANIFEST := $(GTEST_BUILD_DIR)/test-sources.mk
GTEST_FILTER ?= *

ifeq ($(shell uname -s),Darwin)
# Some macOS 26 SDK headers use the C spelling of static_assert with GCC.
GTEST_SDK_CPPFLAGS := -D_Static_assert=static_assert
endif

# Documentation files

# TEST_MANUAL = $(DOCS_PROG_DIR)/go.html

# All documentation files

DOCS = $(DOCS_PROGRAMMER) \
       $(TEST_MANUAL) \
       $(LVB_MANUAL)

# Default rule for documentation files (not suitable for user's
# documentation files, which are derived from *.pod not *.c, or for
# go.html, which is derived from a different directory)

%.html : $(LVB_LIB)
	pod2html $(notdir $*).c > $@

.PHONY: all test tests test-gtest clean

all : $(LVB_PROG) $(DOCS)

#$(LVB_MANUAL) : LVBManual.odt
#	soffice --headless --convert-to pdf:writer_pdf_Export LVBManual.odt

$(LVB_PROG) : $(LVB_LIB) $(LVB_PROG_OBJS) $(LVB_READ_FILE_OBJS)
	$(CXX) $(CFLAGS) $(CXXFLAGS) $(OPENMP_FLAGS) $(LDFLAGS) -o $@ $(LVB_PROG_OBJS) $(LVB_READ_FILE_OBJS) $(LIBS) $(LM)

$(LVB_LIB) : $(LVB_LIB_OBJS)
	$(AR) rc $@ $^
	$(RANLIB) $@

# If the main test script has changed, we should run the tests
$(TEST_MANUAL) : $(TEST_DIR)/COMMON/go
	pod2html $< >$@

test : $(LVB_PROG)
	cd $(TEST_DIR)/COMMON && env \
		LVB_EXECUTABLE="$(CURDIR)/$(LVB_PROG)" \
		LVB_LIBRARY="$(CURDIR)/$(LVB_LIB)" \
		LVB_OTHERLIBS="$(LM)" LVB_HEADER_PATH=".." \
		GPLUSPLUS="$(CXX)" LINKERCPLUSPLUS="$(CXX)" \
		CFLAGS="$(CPPFLAGS) $(CFLAGS) $(CXXFLAGS) $(LVB_CXXFLAGS)" ./go

tests : test	# allow 'make tests' as synonym for 'make test'

test-gtest : $(GTEST_PROG) $(LVB_PROG)
	@if [ "$(GTEST_FILTER)" != '*' ]; then \
		test_list=$$(./$(GTEST_PROG) --gtest_fail_if_no_test_linked --gtest_list_tests --gtest_filter="$(GTEST_FILTER)") || exit $$?; \
		if ! printf '%s\n' "$$test_list" | grep -q '^  [^[:space:]]'; then \
			printf 'No GoogleTest cases match filter "%s"\n' "$(GTEST_FILTER)" >&2; \
			exit 1; \
		fi; \
	fi
	LVB_EXECUTABLE="$(CURDIR)/$(LVB_PROG)" ./$(GTEST_PROG) --gtest_fail_if_no_test_linked --gtest_filter="$(GTEST_FILTER)"

GTEST_LINK_INPUTS := $(GTEST_TEST_OBJS) $(GTEST_OBJS) $(LVB_READ_FILE_OBJS) $(LVB_LIB)
$(GTEST_PROG) : $(GTEST_LINK_INPUTS)
	$(CXX) $(CXXFLAGS) $(GTEST_CXXFLAGS) $(OPENMP_FLAGS) $(LDFLAGS) -o $@ $(GTEST_LINK_INPUTS) $(LM)
	printf '%s\n' 'GTEST_LINKED_SRCS := $(GTEST_SRCS)' > "$(GTEST_MANIFEST).tmp"
	mv "$(GTEST_MANIFEST).tmp" "$(GTEST_MANIFEST)"

# Compare the source lists so adding or removing a test always relinks.
-include $(GTEST_MANIFEST)
ifneq ($(GTEST_LINKED_SRCS),$(GTEST_SRCS))
.PHONY: gtest-sources-changed
$(GTEST_PROG) : gtest-sources-changed
endif

$(GTEST_BUILD_DIR)/%.o : tests/%.cpp Makefile | $(GTEST_RELEASE_DIR)
	mkdir -p "$(@D)"
	$(CXX) $(CPPFLAGS) $(GTEST_SDK_CPPFLAGS) $(CXXFLAGS) $(GTEST_CXXFLAGS) $(OPENMP_FLAGS) \
		-I $(LVB_SRC_DIR) -isystem $(GTEST_SRC_DIR)/include -MMD -MP -c $< -o $@

$(GTEST_OBJS) : $(GTEST_BUILD_DIR)/%.o : Makefile | $(GTEST_RELEASE_DIR)
	$(CXX) $(CPPFLAGS) $(GTEST_SDK_CPPFLAGS) $(CXXFLAGS) $(GTEST_CXXFLAGS) -I $(GTEST_SRC_DIR) \
		-isystem $(GTEST_SRC_DIR)/include -c $(GTEST_SRC_DIR)/src/$*.cc -o $@

$(GTEST_RELEASE_DIR) :
	mkdir -p "$(GTEST_BUILD_DIR)"
	@set -eu; \
		stage=$$(mktemp -d "$(GTEST_BUILD_DIR)/download.XXXXXX"); \
		trap 'rm -rf "$$stage"' EXIT; \
		curl -fsSL --retry 2 "$(GTEST_URL)" -o "$$stage/googletest.tar.gz"; \
		printf '%s  %s\n' "$(GTEST_SHA256)" "$$stage/googletest.tar.gz" | shasum -a 256 -c -; \
		tar -xzf "$$stage/googletest.tar.gz" -C "$$stage"; \
		mv -n "$$stage/googletest-$(GTEST_VERSION)" "$(GTEST_BUILD_DIR)/"

# make clean to remove files generated by a previous make, leaving
# source files
clean :
	rm -f $(LVB_PROG) \
	$(TEST_DIR)/COMMON/test_lib*/*.o \
	$(TEST_DIR)/COMMON/test_lib*/testprog.exe \
	pod2htmd.tmp \
	pod2htmi.tmp \
	$(LVB_LIB) \
	$(LVB_LIB_OBJS) \
	$(LVB_READ_FILE_OBJS) \
	$(LVB_PROG_OBJS) \
	$(LVB_DEPS) \
	$(DOCS)
	rm -rf tests/.build

-include $(LVB_DEPS) $(GTEST_TEST_OBJS:.o=.d)

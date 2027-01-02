# LVB

***Phylogenetic Software Package***

LVB is a maximum-parsimony (MP) phylogenetic inference tool currently under development by the [*Barker Lab Group*](https://www.ed.ac.uk/profile/daniel-barker) at the University of Edinburgh. LVB utilises a simulated annealing algorithm to aid searches within tree space.

Current Developers:\
[*Joseph Guscott*](https://github.com/josephguscott)\
[*Daniel Barker*](https://www.ed.ac.uk/profile/daniel-barker)

[![](https://img.shields.io/badge/Build-Passing-brightgreen)](https://github.com/phylolvb/lvb/releases/tag/3.5)
[![](https://img.shields.io/badge/Core%20Tests-Passing-brightgreen)]()
[![](https://img.shields.io/badge/Current%20Release-4.2-blue)](https://github.com/phylolvb/lvb/releases/tag/3.5)
[![](https://img.shields.io/badge/Release%20Date-04%2F2023-blue)](https://github.com/phylolvb/lvb/releases/tag/3.5)\
[![](https://img.shields.io/badge/DOI%3A-https%3A%2F%2Fdoi.org%2F10.1093%2Fbioinformatics%2Fbtg402-blue)](https://doi.org/10.1093/bioinformatics/btg402)

## Getting started

LVB builds and runs on x86-64 Linux and Intel macOS.

### Linux prerequisites

Install GNU Make, `g++` with OpenMP support, binutils, and Perl. The Makefile uses `g++` by default on Linux.

### Intel macOS prerequisite

On Intel Macs, install GCC via Homebrew:

~~~~
brew install gcc
~~~~

Native Apple Silicon builds are currently blocked by x86-specific assembly in the source.

### Build and test

Clone the repository:

~~~~
git clone https://github.com/phylolvb/lvb
cd lvb/
~~~~

Compile LVB:

~~~~
make
~~~~

Run the 53 legacy tests with `make test` or its alias `make tests`.

Run the new GoogleTest suite with:

~~~~
make test-gtest
~~~~

The GoogleTest suite requires a C++17-capable compiler, `curl`, `shasum`, and
`tar`. On the first run, it downloads and verifies the pinned GoogleTest
release from GitHub, then builds it with the compiler selected by `CXX`.
The download and build artifacts live under `tests/.build/`.

`make test-gtest` discovers `*_test.cpp` files in `tests/unit/`,
`tests/integration/`, and `tests/e2e/`. The parser and CLI tests reuse the
legacy alignment fixtures. The CLI tests copy inputs into per-case temporary
directories. Successful cases run with fixed search seeds, and cases that
used the default seed in the legacy suite also run without a seed argument.

Use a GoogleTest filter to run a specific suite or case. A filter that matches
no tests fails the target.

~~~~
make test-gtest GTEST_FILTER='PhylipIntegrationTest.*'
make test-gtest GTEST_FILTER='LegacyCli/*'
make test-gtest GTEST_FILTER='DefaultSeedCli/*'
~~~~

If you use LVB, please cite the following paper:

* Barker D (2004) LVB: parsimony and simulated annealing in the search for phylogenetic trees. *Bioinformatics*, **20**, 274-275. https://doi.org/10.1093/bioinformatics/btg402 

For further guidance, [see the Wiki tab](https://github.com/phylolvb/lvb/wiki).

---

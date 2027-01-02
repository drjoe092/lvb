# LVB test suite assessment

The current suite provides a useful baseline for legacy parser behavior and search scores. Its strongest checks compare PHYLIP names and sequences with explicit expected data. Most search tests check one number from the terminal. These can detect a change in the reported result while leaving the actual tree, the correctness of its score, and the validity of the files delivered to the user unverified.

This is an inventory of the 53 existing cases and their assertions, based on the fixtures, Perl scripts, C++ test drivers, and relevant production code. The preceding build verification recorded 53 passing cases with GCC 15 on Intel macOS. That run supplies a baseline for the existing assertions. This assessment does not measure executed line or branch coverage.

## Test levels in practice

| Level | Cases | What runs |
| --- | ---: | --- |
| Unit and diagnostic | 13 | Small drivers call production allocation, string, diagnostic, math, or RNG functions. Some functions intentionally terminate the driver. |
| Integration | 4 | Drivers load real PHYLIP files through production parser and wrapper code and inspect the resulting data. |
| End-to-end | 33 | Scripts invoke the actual CLI with fixture files and inspect exit status and stdout. |
| Placeholder or standalone demonstration | 3 | Drivers print success unconditionally or exercise test-local code without calling the corresponding LVB implementation. |

All four groups use the same runner and directory layout. The runner's only build distinction is whether the directory name starts with `test_lib`.

## How the suite runs

[`make test`](Makefile#L171) builds LVB, then launches [`test/src/COMMON/go`](test/src/COMMON/go#L164) with compiler, flags, archive, and executable paths in environment variables. The runner discovers names starting with `test` or accepts `--test NAME` for an individual case. It enters each fixture directory in turn. For the 20 `test_lib` directories, it compiles and links a separate `Main.c` with the static library and parser objects. The files have a C suffix but use the C++ compiler. Each directory then runs its own Perl script.

The scripts usually capture the child's raw process status and stdout, apply regexes, and print `test passed` or `test failed`. The top-level runner searches the script's stdout for the pass phrase. It has no per-case timeout and displays little about a failure beyond its name. Several cases discard stderr. Tests write in the fixture directory. The runner takes a before-and-after directory listing and removes newly seen filenames, while many case scripts also delete `outtree` explicitly.

There are several concrete sources of fragile results:

- The runner decides whether compilation failed by checking whether the compiler command emitted stdout. Compiler errors usually go to stderr. Compile and link commands use shell strings joined by a semicolon, so linking can proceed after a failed compilation. Leftover objects or executables can affect a rerun.
- The runner does not check the Perl child's exit status. The hash and vector scripts also ignore their own compiled child's status. Some paths are quoted and others are interpolated directly into shell commands, so a checkout path containing spaces can break some cases.
- Scans for generic fatal text accept several unrelated errors. Cleanup compares filenames as regexes and works in shared fixture directories, making interrupted and concurrent runs hard to isolate.
- Only four of the 24 successful CLI cases explicitly set a seed. The others use the clock-derived default. Some tiny fixtures may give stable answers across seeds, but a failure in an unseeded case is harder to reproduce.

## What the compiled cases assert

| Existing cases | Actual assertion | Boundaries of the check |
| --- | --- | --- |
| `alloc_pos`, `salloc` | Zero-byte allocation returns null. Two positive buffers can be written and released. A string allocation, copy and free cycle repeats 50,000 times. | No over-limit assertion, simulated allocation failure, or leak detection. |
| `cistrcmp`, `nextnonwspc`, `supper` | Case-insensitive equality and inequality, the first non-whitespace pointer for three strings, and in-place uppercase conversion including empty input and pointer identity. | The uppercase test allocates `strlen(s)` bytes before copying the terminator. It can pass despite a one-byte out-of-bounds write in the test itself. |
| `crash`, `scream` | Formatted fatal output and nonzero status. The warning case compares stdout byte for byte with its `good` file and confirms control returned. | The fatal case does not distinguish a specific failure code or signal. |
| `exp_wrapper_overflow`, `exp_wrapper_underflow`, `log_wrapper`, `pow_wrapper_domain_1`, `pow_wrapper_domain_2` | Nonzero status and a function-specific diagnostic for `exp(DBL_MAX)`, `exp(-DBL_MAX)`, `log(-1)`, `pow(0, 0)`, and `pow(-3, 1.5)`. | No successful numeric results, ordinary boundaries, or precision assertions. |
| `randpint` | Five million loop samples fall within 0 through 20,000 inclusive and vary from the first value at least once. | Clock-seeded. No repeatability, zero or one upper bound, or distribution check. |
| `phylip_dna_matrin_interleaved`, `phylip_dna_matrin_sequential` | Both layouts yield exactly five taxa and 42 sites, with every name and sequence compared to an expected string, including a fixture with an ambiguous base. | One known matrix in two layouts. The fixtures do not exercise parser error handling. |
| `phylip_dna_matrin_simple` | Exact names and sequences for six taxa and 13 sites. | It reads the same file twice into separate buffers. Comments call the buffers interleaved and sequential, but both reads use the same path and format. |
| `phylip_mat_dims_in` | Two reads report 10 sequences and 63 sites. | The function also returns a maximum name length, which the test never checks. |
| `hash_check`, `vector_check`, `sset_check` | The first hashes the last line of a file using a test-local function and compares a fixed `std::hash` value. The second searches a local vector for one present and one absent integer. The third prints success and exits. | None calls the corresponding production tree-hashing, deduplication, or site-set code. The fixed hash and the GCC-specific `bits/stdc++.h` also tie the demonstrations to toolchain details. |

The full names for the table have a `test_lib_` prefix. See the [compiled drivers](test/src/COMMON/), the [uppercase buffer allocation](test/src/COMMON/test_lib_supper/Main.c#L61), and the [production hash code](src/Hash.cpp#L49).

## What the CLI cases assert

| Existing family | Cases | Assertion |
| --- | ---: | --- |
| `test_matrix_*_length` | 4 | Successful run and an exact printed score. PHYLIP, FASTA and NEXUS expect 9. CLUSTAL expects 18. These cases do not inspect the parsed alignments. |
| `test_matrix_format`, `test_matrix_*_format` | 5 | Nonzero status and stdout containing `FATAL ERROR` without an assertion message, on one malformed or mismatched fixture for each invocation. The generic case uses the default PHYLIP reader. |
| `test_matrix_filename` | 1 | Running with the default `infile` absent produces nonzero status and the file-missing diagnostic. The directory has a file named `data`, but the invocation never passes `-i data`. |
| `test_min_m`, `test_min_m_2`, `test_min_n` | 3 | A one-site constant alignment, a fixture declaring one site with no sequence data, and a three-taxon alignment all exit nonzero with generic fatal output and no assertion message. The tests do not establish which validation rejected the fixture. |
| `test_treelength_*` | 14 | Successful run and an exact printed score. Small cases expect 1, 5, 4 or 9. The four larger score cases expect 1846, 1628, 297 and 1006. There are explicit `-a1` and `-a2` cases on the same small alignment and eight cases requesting two or three threads. |
| `test_trees_recovered_*` | 6 | Successful run and an exact printed topology count of 15, 3, 1, 105, 1 or 1 in suffix order `1, 2, 3, 4, 6, 7`. The scripts do not read the recovered trees. |

The 14 scoring cases and six topology-count cases reuse **eight byte-distinct alignment fixtures**. This repetition is useful when varying CLI options. Moving the arguments and expectations into a case table could retain those variations without copying the input files. See the [score checks](test/src/COMMON/test_treelength_2_a2/runtest#L44), [topology count check](test/src/COMMON/test_trees_recovered_4/runtest#L44), and [minimum-data check](test/src/COMMON/test_min_m/runtest#L44).

### What the threading cases prove

Five of the eight thread-labelled cases use alignments with 2, 4, 27, 59 or 705 input sites. Even before constant columns are removed, they cannot exceed the 60 packed-word threshold for parallel scoring. Each word holds 16 sites. These cases can check a score when a thread option is supplied, but they cannot verify the parallel scoring branch. Where a script checks `PThreads`, the banner reports the requested number or runtime maximum, which does not establish the team size used by the scoring routine.

The three larger fixtures give some coverage for runs configured for two or three threads. The suite never directly evaluates the same fixed tree and alignment with serial and parallel scoring, checks the worker count in that routine, or compares results when the runtime supplies fewer threads than requested. See [the thread banner](src/SearchParameters.c#L152), [thread selection](src/MemoryOperations.c#L135), and [the scorer](src/TreeEvaluation.c#L63).

## What is missing or only exercised indirectly

| Area | Missing assertion |
| --- | --- |
| Scoring and preprocessing | An independent score for a supplied tree, a small reference scorer for comparison, exact columns removed during preprocessing, explicit gap and ambiguity rules, packed-word boundaries, and agreement between full and incremental rescoring. Existing search scores combine many of these steps into one output number. |
| Tree operations and topology identity | Tree invariants after NNI, SPR, TBR or rerooting. Equality under rerooting or child reordering, distinction between different topologies, and correct insertion, deduplication and reset of production tree stacks. Printed counts are aggregate checks and the similarly named compiled cases do not call the production functions. |
| Search and reproducibility | Same seed and settings giving reproducible results, explicit `-a0`, linear cooling, the maximum-tree setting, and independent checks of the intermediate search logic. The explicit algorithm tests only check that two configurations report the same score on one small matrix. |
| Input contract | Exact names and sequences for FASTA, NEXUS, and CLUSTAL. Focused cases for count or length mismatches, illegal symbols, blanks and line-ending handling, and the diagnostic for each failure. |
| CLI contract | Help versus invalid-option exit status, missing option arguments, invalid or out-of-range numeric values, valid custom `-i` and `-o` paths, spaces in filenames, and output-open errors. |
| Output contract | File existence and valid Newick, exact taxa, distinct topologies, agreement between the output tree count and the reported count, independent scoring of a returned tree, and the TSV header and fields. Verbose and algorithm-2 artifacts also go unchecked. |
| Runtime and builds | Dedicated sanitizer runs, platform/compiler coverage, parallel scoring parity with a known answer, and performance regression checks. A local green run is evidence for that toolchain and run configuration. |

## What to carry into the replacement suite

1. **Preserve the evidence already in the fixtures.** Keep the exact PHYLIP expectations, known CLI scores and small-matrix topology counts as characterization cases. Combine repeated inputs into parameterized cases. Treat the three placeholder or demonstration cases as gaps in production coverage.
2. **Put direct production checks in GoogleTest.** Start with an independently scored small tree, topology equality and deduplication, and a serial/parallel comparison on the same tree. Use real fixture files for the four parser integrations and expand exact parsed-data assertions to the other formats. Keep process-terminating diagnostic cases isolated from the rest of the test executable.
3. **Use a subprocess-based CLI suite in temporary directories.** Pass arguments without a shell, set a fixed seed, enforce timeouts, and retain stdout and stderr on failure. Assert exit status, parse the TSV and Newick files, and add targeted error cases. Check exact counts where the expected topology set is established by the fixture.
4. **Keep a single entry point with separate test levels.** Register unit, integration and CLI cases separately so they can run individually and report failures with their case names and assertion values. Run the old and new suites together during migration and remove each Perl case once its behavior is accounted for.

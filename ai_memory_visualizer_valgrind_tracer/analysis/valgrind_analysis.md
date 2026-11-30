# Valgrind Analysis

## Environment and commands
Valgrind does not run on macOS (Apple Silicon), so I ran everything in a Docker container (Ubuntu 22.04, arm64, Valgrind 3.18.1). Programs were compiled with `-g -O0` so Valgrind reports line numbers:

```bash
gcc -g -O0 -o <program> <program>.c
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./<program>
```

Note: every program also shows a 1,024-byte block. This is the `stdio` buffer allocated by `printf`/`puts` inside the C library, not by my code.

## Summary

| Program | Valgrind result | Classification | Memory object |
|---|---|---|---|
| aliasing_example | 3 errors (2 invalid reads, 1 invalid write), no leak | use-after-free through alias `b` | 20-byte block from `malloc` at line 12 |
| heap_example | 1 leak: 6 bytes definitely lost | leak due to lost ownership | `alice->name` (6 bytes) |
| crash_example | 1 invalid write at address 0x0, then SIGSEGV | NULL pointer dereference | none (`nums` is NULL) |
| stack_example | 0 errors | none | none (stack only) |

No uninitialised-memory warnings ("Conditional jump depends on uninitialised value") appeared in any program.

## 1. aliasing_example.c

Key output (first error, the other two have the same structure):

```text
Invalid read of size 4
   at main (aliasing_example.c:42)
 Address 0x4a3f488 is 8 bytes inside a block of size 20 free'd
   at free ... by main (aliasing_example.c:38)
 Block was alloc'd at
   at malloc ... by make_numbers (aliasing_example.c:12) by main (aliasing_example.c:30)
```

| # | Line | Error | Offset | Code |
|---|---|---|---|---|
| 1 | 42 | Invalid read of size 4 | 8 bytes (`b[2]`) | `printf(... b[2])` |
| 2 | 44 | Invalid write of size 4 | 12 bytes (`b[3]`) | `b[3] = 1234;` |
| 3 | 45 | Invalid read of size 4 | 12 bytes (`b[3]`) | `printf(... b[3])` |

- **Memory object:** the 20-byte `int` array allocated by `malloc` at line 12 (inside `make_numbers`, called from `main` at line 30) and freed by `free(a)` at line 38.
- **Misuse:** use-after-free through an alias. At line 34 `b = a` copies the heap address, so `a` and `b` both point to the same block. `free(a)` at line 38 ends the lifetime of the block, but `b` (a variable in the stack frame of `main`) still holds the same address. Lines 42, 44 and 45 access the block after its lifetime ended.
- **Error 3 is easy to miss:** line 44 writes `b[3]`, and line 45 reads `b[3]` again in the `printf`, so Valgrind reports a second invalid access in a different line.
- **No leak:** `All heap blocks were freed`, because the block was freed once (at line 38).
- **Link to my memory map:** this matches Section 2 of `memory_maps.md` (after line 38 both `a` and `b` are dangling).
- On my macOS run the same program printed `b[2]=0` after `free`, while under Valgrind on Linux it printed `22`. The result of reading freed memory is not defined, but Valgrind detects it in both cases.

## 2. heap_example.c

Key output:

```text
6 bytes in 1 blocks are definitely lost in loss record 1 of 1
   at malloc ... by person_new (heap_example.c:21) by main (heap_example.c:51)
HEAP SUMMARY: total heap usage: 5 allocs, 4 frees, 1,066 bytes allocated
```

- **Memory object:** `alice->name`, the 6-byte block ("Alice\0") allocated at line 21 when `main` calls `person_new("Alice", 30)` at line 51. The stack trace shows where the block was allocated, not where the mistake is.
- **Misuse:** leak due to lost ownership. `person_free_partial` (line 41, `free(p)`) frees only the `Person` struct. The struct held the only pointer to the name block (`p->name`), so after line 41 no pointer to it remains and it can never be freed. That is why Valgrind says `definitely lost`, not `still reachable`.
- **Counting:** 5 allocations = struct + name for `alice`, struct + name for `bob`, and the 1,024-byte `printf` buffer. 4 frees = `bob->name`, `bob`, `alice` and the `printf` buffer. The missing free is `alice->name`.
- **Why `bob` is clean:** `main` frees `bob->name` first (line 66) and the struct second (line 67), so the pointer is not lost before it is used.
- `ERROR SUMMARY: 1 errors` is this leak. There are no invalid reads or writes.
- **Link to my memory map:** matches Section 3 of `memory_maps.md`.

## 3. crash_example.c

Key output:

```text
Invalid write of size 4
   at main (crash_example.c:32)
 Address 0x0 is not stack'd, malloc'd or (recently) free'd
Process terminating with default action of signal 11 (SIGSEGV)
 Access not within mapped region at address 0x0
1,024 bytes in 1 blocks are still reachable (allocated by puts, line 27)
```

- **Memory object:** none. `nums` holds `NULL`, there is no block at all.
- **Misuse:** NULL pointer dereference. In `main`, `n = 0` (line 25). `allocate_numbers(0)` returns `NULL` at line 10 before calling `malloc`. `main` stores it in `nums` (line 30) and never checks it, then writes `nums[0] = 42` at line 32.
- **Why it is not use-after-free:** Valgrind says address 0x0 is not in any block, neither live nor freed.
- **The 1,024 bytes `still reachable`** are the `stdio` buffer allocated by `puts` at line 27. It is not a leak from my code: the process was killed by SIGSEGV before the C library could release it. `free(nums)` at line 36 was never reached either.
- The message about "stack overflow" is generic text that Valgrind prints for every SIGSEGV. It does not apply here.

## 4. stack_example.c

- 0 errors, no leaks. The only heap block (1,024 bytes) is the `printf` buffer and it was freed at exit.
- No uninitialised reads: only `local_buf[0]` is read, and it is written at line 10 first.
- This program uses only stack memory, so Valgrind has nothing to report about heap use.
- The printed addresses confirm Section 1 of `memory_maps.md`: `&local_int` equals `p_local` (alias), and `marker` has the same address and value at `[enter]` and `[exit]` of the same depth. Addresses decrease by 0x30 (48 bytes) per recursion level, so the stack grows toward lower addresses.

## 5. AI Mistake and Correction

- **What the AI said:** When I asked an AI assistant to summarize my Valgrind results, it wrote about `stack_example.c` (originally in Arabic, translated): "All variables are initialized and read within their correct lifetime." (Arabic original: "جميع المتغيرات تتم تهيئتها وقراءتها ضمن عمرها الافتراضي الصحيح"). It based this on Valgrind reporting 0 errors.
- **Why it was wrong/incomplete:** It is not true that all variables are initialized. In `dump_frame` (`stack_example.c`), `char local_buf[16]` is declared at line 6, but only `local_buf[0]` (line 9) and `local_buf[1]` (line 10) are written. The bytes `local_buf[2]` to `local_buf[15]` stay uninitialized in every call. Valgrind reports 0 errors because Memcheck only complains when an uninitialized byte is actually used (in a conditional jump, as an address, or in a system call). Here the program only reads `local_buf[0]`, which is initialized, and prints the address of the array. So "0 errors" means "no uninitialized value is used", not "no uninitialized memory exists".
- **How I verified it:** I read `dump_frame` in `stack_example.c` line by line: line 6 declares the 16-byte array, lines 9-10 write two bytes, and the later `printf` calls only read `local_buf[0]` and the array address. Valgrind's output for `stack_example` also shows `0 errors from 0 contexts`, which is consistent with unused (not initialized) bytes. I also wrote a small test (`/tmp/t.c`, outside the repository) that writes only `buf[0]` and `buf[1]` of a `char buf[16]` and then uses `buf[5]` in an `if`. Valgrind reported `Conditional jump or move depends on uninitialised value(s)` at `t.c:7`, with the value "created by a stack allocation" in `main`. This confirms that Memcheck reports uninitialized bytes only when they are actually used.
- **Corrected version:** `stack_example` has no Valgrind errors and no leaks, but 14 bytes of `local_buf` in each `dump_frame` frame are uninitialized stack memory that the program never reads. The accurate statement is: "no uninitialized value is used, so Memcheck reports nothing", not "all variables are initialized".

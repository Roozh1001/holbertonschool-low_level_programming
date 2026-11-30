# Memory Maps

Note: addresses are shown symbolically (e.g. `H`) because real addresses change on every run (ASLR). In my run of `aliasing_example`, `H` was `0x14c6060a0`. Line numbers refer to the files in `programs/`.

## 1. stack_example.c

### Stack frames (at `dump_frame("enter", 3)`, line 22)

| Frame (stack) | Variables | Created | Destroyed |
|---|---|---|---|
| `main` | none | line 32 | line 37 |
| `walk_stack(0,3)` | `depth=0`, `max_depth=3`, `marker=0` | line 35 call | line 30 |
| `walk_stack(1,3)` | `marker=10` | line 26 call | line 30 |
| `walk_stack(2,3)` | `marker=20` | line 26 call | line 30 |
| `walk_stack(3,3)` | `marker=30` | line 26 call | line 30 |
| `dump_frame("enter",3)` | `local_int=103`, `local_buf[16]`, `p_local`, `label`, `depth` | line 22 call | line 17 |

Everything above is stack memory. There is no heap allocation in this program. The string literal `"enter"` pointed to by `label` is in read-only static data, not in the stack or heap.

### Step-by-step
- Calls go `walk_stack(0) -> dump_frame(enter) -> back -> walk_stack(1) -> ... -> walk_stack(3)`. Each `dump_frame` frame is destroyed at line 17 before the next `walk_stack` starts.
- At depth 3 the condition at line 25 is false, so recursion stops. Then `dump_frame("exit", 3)` runs (line 28) and `walk_stack(3)` ends at line 30. The same happens for depths 2, 1, 0.

### Lifetimes
- `marker` of `walk_stack(d)` is created at line 21 and stays alive during the whole recursive call at line 26. It is destroyed only at line 30. That is why line 29 (exit) prints the same address and value of `marker` that line 23 (enter) printed for the same depth.
- `local_int`, `local_buf`, `p_local` of `dump_frame` live from line 5 to line 17 of one call only. A new call gets a new frame.

### Aliasing
- `p_local` (line 7) holds `&local_int`, so `&local_int` and `p_local` print the same value. `p_local` itself is a separate variable with its own address.
- `local_buf` (as a value) equals `&local_buf[0]`.

## 2. aliasing_example.c

| After line | `main` frame (stack) | Heap |
|---|---|---|
| 30 | `a=H`, `b=NULL`, `n=5` | block at `H`, 20 bytes: `[0, 11, 22, 33, 44]` |
| 34 | `a=H`, `b=H` | same block (alias) |
| 38 `free(a)` | `a=H`, `b=H` (unchanged) | block at `H` is no longer owned by the program |
| 42 | read `b[2]` (offset 8 bytes) | undefined behavior |
| 44 | write `b[3]` (offset 12 bytes) | undefined behavior |

### Lifetimes
- `a`, `b`, `n` (stack): from lines 24-26 until `main` ends at line 48.
- `i`, `arr`, `n` of `make_numbers` (stack): from lines 4-7 until line 20. The frame disappears when the function returns, but the heap block survives because the value of `arr` (`H`) was copied into `a` at line 30.
- The 20-byte array (heap): created by `malloc` at line 12, ends at `free(a)` at line 38.

### Pointer aliasing
- From line 34, `a` and `b` both hold `H`: they alias the same heap block. They are two different stack variables (`&a != &b`).
- `free(a)` receives a copy of the value of `a`, so it cannot set `a` to `NULL`. After line 38, both `a` and `b` are dangling, not only `b`.
- Line 42 reads and line 44 writes memory that the program no longer owns.

## 3. heap_example.c

| Block | Size (64-bit) | Allocated | Freed |
|---|---|---|---|
| `alice` (struct Person) | 16 bytes | line 14 (called at line 51) | line 41 (called at line 69) |
| `alice->name` ("Alice\0") | 6 bytes | line 21 | never freed |
| `bob` (struct Person) | 16 bytes | line 14 (called at line 52) | line 67 |
| `bob->name` ("Bob\0") | 4 bytes | line 21 | line 66 |

- `alice` and `bob` (the pointers) are stack variables of `main`. The structs and names are heap blocks.
- **Leak:** `person_free_partial` (lines 36-42) frees only the struct. After line 41 no pointer to `alice->name` remains, so that 6-byte block is still allocated but unreachable until the program exits.
- `bob` is freed in the right order: the name at line 66, then the struct at line 67. After line 67 the variable `bob` still holds the old address (dangling) but it is not used again.
- `"Alice"` and `"Bob"` string literals are static read-only data. `p->name` is a copy of them in the heap.

## 4. AI Mistake and Correction

- **What the AI said:** For `aliasing_example.c`, line 38 `free(a)`, the AI said (translated from Arabic) that ownership of the address 0x5000 "returns to the operating system", and that `free` "orders the system to release" the block.
- **Why it was wrong/incomplete:** `free` is a C library function. It gives the block back to the allocator inside the same process, not to the operating system. The block usually stays mapped in the program's address space and `malloc` may reuse it later. Only some cases (for example very large blocks) are returned to the OS. This matters because lines 42 and 44 do not necessarily crash: the error stays silent.
- **Second, minor imprecision:** For line 36 the AI said the program "prints the address of a and the address of b". It actually prints the values stored in `a` and `b` (the heap address `H`), not `&a` and `&b`, which are different addresses in the stack.
- **How I verified it:** I ran `./aliasing_example` on macOS. Before `free(a)`, line 36 printed `a=0x14c6060a0 b=0x14c6060a0 a[2]=22 b[2]=22`, so `a` and `b` hold the same heap address. After `free(a)`, line 42 printed `reading b[2]=0` (it was 22 before) and line 44/45 printed `wrote b[3]=1234`, and the program exited without crashing. So the freed block was still readable and writable, but its content had changed, which is consistent with the allocator reusing or modifying the freed block, not with the OS taking the memory back. This is still undefined behavior.
- **Corrected version:** After `free(a)` at line 38, the block of 20 bytes at `H` goes back to the allocator of the C library inside the process. `a` and `b` stay in the stack frame of `main` and still hold `H`, but the program no longer owns the block, so reading `b[2]` at line 42 and writing `b[3]` at line 44 are undefined behavior even if the program does not crash.

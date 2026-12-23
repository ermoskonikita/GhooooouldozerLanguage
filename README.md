# Virtual Machine & Interpreter (C++)

A custom stack-based virtual machine (VM), compiler/translator, and toolchain for executing custom bytecode, written in modern C++20.

## Project Architecture

The project implements the full source code processing pipeline — from lexical analysis to instruction execution inside the virtual machine:

1. **Lexical Analysis (`Lexer.h`, `Lexer.cpp`, `Token.h`)** — tokenizes source code with support for integers, floating-point numbers, strings, character literals (including escape sequences `\n`, `\t`, `\0`, `\'`, `\"`, `\\`), boolean literals `true`/`false`, built-in operations (`copy`, `length`, type casts), and single-line comments `//`.

2. **Syntax Analysis (`Parser.h`, `Parser.cpp`, `MethodID.h`)** — two-pass token parsing:

   * pre-indexing of function signatures (`collectFunctions`) to support forward references and argument count validation;

   * intermediate representation generation separating global and local scopes, parsing array literals (`[...]`), indexing (`a[i]`), postfix chains, and dot-notation method calls (`.push_back()`, `.size()`, `.find()`, etc.);

   * accurate operator precedence table (including a dedicated `parseEquals` level for `==`/`!=` below `<`, `<=`, `>`, `>=`), `if / else if / else` chains, and `while`/`for` loops with `break` and `continue`.

3. **Assembler (`Assembler.h`, `Assembler.cpp`, `OpCode.h`)** — two-pass generation of compact binary bytecode with jump/function label resolution and multi-byte operand encoding (`little-endian`).

4. **Virtual Machine (`Virtual_Machine.h`, `Virtual_Machine.cpp`)** — stack-based bytecode interpreter with dynamically typed values (`std::variant`), global and frame-based local memory, function calls, recursion, and a unified heap for reference objects (`HeapObject`: strings and heterogeneous dynamic arrays).

## Type System and Language Features

* **Dynamic Typing (`Value`):**

  * **Integers (`int32_t`)** — 32-bit signed arithmetic with overflow checking and support for bitwise operations (`&`, `|`, `^`, `~`, `<<`, `>>`), increment/decrement (`++`, `--`), and modulo (`%`).

  * **Floating-Point Numbers (`double`)** — 64-bit IEEE 754 floating-point numbers with automatic type promotion in mixed arithmetic and overflow protection (`std::isfinite`).

  * **Characters (`char`)** — single-byte character type supporting codes `0..255`, arithmetic shifts (`'a' + 1` -> `'b'`, `'c' - 'a'` -> `2`), repetition into strings (`'*' * 5` -> `"*****"`), and conversion to numeric code in operations with `double`.

  * **Strings (`ObjectRef` -> `std::string`)** — heap-allocated strings with concatenation (`+`, including mixed numbers and characters), repetition (`*`), lexicographical comparison (`<`, `<=`, `>`, `>=`, `==`, `!=` by content), length retrieval (`length(s)` / `s.size()`), character-level read/write, and indexed increment/decrement (`s[i]`, `s[i]++`, `++s[i]`).

  * **Booleans (`true` / `false`)** — compiled to `1` and `0`; conditionals and logical operators (`&&`, `||`, `!`) support short-circuit evaluation, truthiness checks (`is_truthy`) for all types (`0`, `0.0`, `'\0'`, empty string `""`, and empty array `[]` are falsy), and normalization of `&&`/`||` results to `int32_t` (`0` or `1`).

  * **Heterogeneous Dynamic Arrays (`ObjectRef` -> `std::deque<Value>`)** — heap-allocated dynamic lists/deques created via literals `[a, b, c]`, capable of storing elements of any supported types simultaneously, including nested and cyclic arrays. Array comparison (`==`, `!=`) is performed by reference.

* **Container Methods and Copying:**

  * **Common methods (strings and arrays):** `size()`, `empty()`, `front()`, `back()`.

  * **String methods:** `find(char | string)` (returns the index of the first occurrence or `-1`). String methods do not mutate the string.

  * **Array methods:**

    * insertion and removal: `push_back(val)`, `pop_back()`, `push_front(val)`, `pop_front()`, `insert(idx, val)`, `erase(idx)`, `clear()`, `resize(n)`;

    * search: `find(val)` (returns the index of the first occurrence or `-1` using `values_equal`).

    * Method chaining is supported, e.g., `a.clear().push_back(42).front()`.

  * **Copying (`copy(x)`):** creates an independent copy of a string or a shallow copy of an array on the heap (primitives are returned unchanged).

* **Type Casting and Input:**

  * Explicit type casts: `int(x)`, `double(x)`, `char(x)`, `string(x)`, `bool(x)`.

  * Interactive input with an optional prompt: `input("...")` / `input`, `input_char("...")` / `input_char`, `input_str("...")` / `input_str`.

* **Functions and Scoping:**

  * User-defined functions (`func`), nested, recursive, and mutually recursive calls, and implicit return of `0` when `return` is omitted.

  * Strings and arrays are passed by reference (`ObjectRef`), while primitives (`int32_t`, `double`, `char`) are passed by value.

  * Isolated local stack frames for parameters and local variables inside functions (parameters shadow global variables with the same name).

* **Memory Model:**

  * **Operand Stack (`stack`)** — used for expression evaluation, argument passing, and function return values.

  * **Global Memory (`variables`)** — 1024 slots for global variables and heap object references.

  * **Local Variables Stack (`locals_stack`) and Frame Pointer (`fp`)** — contiguous stack of function call frames: `ENTER` reserves slots for parameters and local variables on entry, and `RET` automatically releases the frame on exit.

  * **Heap (`heap`)** — dynamic allocation for strings (`PUSH_STR`, `INPUT_STR`, `COPY`, `+`/`*`/`TO_STR`) and arrays (`BUILD_ARRAY`, `COPY`) via a unified `ObjectRef` handle with bounds checking on indexed access.

  * **Call Stack (`call_stack`)** — stores return frames (`return_ip`, `prev_fp`) to restore execution flow and the base address of local variables.

* **Safety and Error Handling:**

  * Strict overflow and underflow checks on the operand stack, local stack, heap, and call stack.

  * Protection against 32-bit signed integer overflow (`ADD`, `SUB`, `MUL`, `DIV`, `MOD`, `NEG`, `INC`, `DEC`), character code overflow outside `0..255`, and division by zero.

  * Protection against infinite recursion when printing cyclic arrays (printed as `[...]`, max depth is 100).

  * Validation of jump targets (`JMP`, `JZ`, `JNZ`, `CALL`), array/string bounds, and variable indices with descriptive `std::runtime_error` exceptions.

## Instruction Set (OpCodes)

| Category | Instructions | Description |
| ----- | ----- | ----- |
| **Stack & Literals** | `PUSH`, `PUSH_DOUBLE`, `PUSH_CHAR`, `PUSH_STR`, `POP`, `DUP`, `DUP2`, `SWAP`, `SWAP3` | Push constants (`int32`, `double`, `char`, `string`) and manipulate the operand stack |
| **Arithmetic** | `ADD`, `SUB`, `MUL`, `DIV`, `MOD`, `NEG`, `INC`, `DEC` | Polymorphic arithmetic, increment/decrement, string concatenation and repetition with overflow checks |
| **Bitwise Operations** | `BAND`, `BOR`, `BXOR`, `BNOT`, `SHL`, `SHR` | Bitwise AND, OR, XOR, NOT, and bit shifts for 32-bit integers |
| **Comparison & Logic** | `LT`, `LE`, `GT`, `GE`, `EQ`, `NE`, `AND`, `OR`, `NOT` | Logical operations and comparisons for numbers, characters, strings, and array references |
| **Global Memory & Heap** | `LOAD`, `STORE`, `GET_INDEX`, `SET_INDEX`, `BUILD_ARRAY` | Global variable access, string/array indexing, and dynamic array creation on the heap |
| **Local Memory (Functions)** | `ENTER`, `LOAD_LOCAL`, `STORE_LOCAL` | Function frame allocation and local variable access |
| **Built-ins & Methods** | `LEN`, `COPY`, `CALL_METHOD` | String/array length, string/array copying, and method dispatch (`MethodID`) |
| **Type Casting** | `TO_INT`, `TO_DOUBLE`, `TO_CHAR`, `TO_STR`, `TO_BOOL` | Value conversion between `int`, `double`, `char`, `string`, and `bool` |
| **Control Flow** | `JMP`, `JZ`, `JNZ`, `CALL`, `RET`, `HALT` | Unconditional/conditional jumps, function call/return, and VM halt |
| **I/O** | `PRINT`, `INPUT`, `INPUT_CHAR`, `INPUT_STR` | Print any value (including nested and cyclic arrays) and interactive prompted input |

## Build and Run

The project supports building with **CMake** and **Visual Studio** (compatible with MSVC, GCC / MinGW, and Clang).

### Requirements

* A compiler supporting **C++20** or newer

* **CMake** `3.16` or higher

### Build Instructions

```bash
# 1. Clone the repository
git clone https://github.com/ermoskonikita/GhooooouldozerLanguage.git
cd GhooooouldozerLanguage

# 2. Configure and build
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

# 3. Run
cd build
./VirtualMachine                  # Runs code.txt by default
./VirtualMachine path/to/file.txt # Or a specified script file
```
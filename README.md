# Virtual Machine & Interpreter (C++)

A custom stack-based virtual machine (VM), compiler/translator, and toolchain for executing custom bytecode, written in modern C++20.

## Project Architecture

The project implements the full source code processing pipeline — from lexical analysis to instruction execution inside the virtual machine:

1. **Lexical Analysis (`Lexer.h`, `Lexer.cpp`, `Token.h`)** — tokenizes source code with support for integers, floating-point numbers, strings, character literals (including escape sequences `\n`, `\t`, `\0`, `\'`, `\"`, `\\`), boolean literals `true`/`false`, keywords (including `struct`, `func`, built-in operations `copy`, `length`, and type casts), punctuation (`.`, `{`, `}`, `;`, etc.), `++`/`--`, compound assignment operators (`+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=`), and single-line comments `//`.

2. **Syntax Analysis (`Parser.h`, `Parser.cpp`, `MethodID.h`)** — three-pass token parsing:

   * pre-indexing of top-level `struct` declarations (`collectTypes`) to support forward references, reject methods and duplicate fields, and intern field names globally (`internField` -> `field_name_ids`, `field_names`);

   * pre-indexing of top-level function signatures (`collectFunctions`) to support forward references, prevent collisions with type names, and validate parameter names and counts;

   * intermediate representation generation (`parse`, skipping `struct` declarations via `skipTypeDecl`) separating global and local scopes, parsing array literals (`[...]`), struct initializers (`TypeName { field = value; }`), indexing (`a[i]`), field access (`.field`), postfix chains (`parsePostfixChain`), prefix/postfix `++`/`--` and compound assignments on variables/indices/fields, and dot-notation method calls (`.push_back()`, `.size()`, `.find()`, etc.);

   * accurate operator precedence table (including a dedicated `parseEquals` level for `==`/`!=` below `<`, `<=`, `>`, `>=`), `if / else if / else` chains, and `while`/`for` loops with `break` and `continue`.

3. **Assembler (`Assembler.h`, `Assembler.cpp`, `OpCode.h`)** — two-pass generation of compact binary bytecode with jump/function label resolution, a `SimpleOps` table for single-byte instructions (including `GET_FIELD` and `SET_FIELD`), and multi-byte operand encoding (`little-endian`, including 3-byte `NEW_OBJ <type_id>` with `uint16_t` encoding via `PushUint16Arg`).

4. **Virtual Machine (`Virtual_Machine.h`, `Virtual_Machine.cpp`)** — stack-based bytecode interpreter with dynamically typed values (`std::variant`), global and frame-based local memory, function calls, recursion, type/field metadata tables (`typeInfos`, `fieldNames`), and a unified heap for reference objects (`HeapObject`: strings, heterogeneous dynamic arrays, and struct instances `Instance`).

## Type System and Language Features

* **Dynamic Typing (`Value`):**

  * **Integers (`int32_t`)** — 32-bit signed arithmetic with overflow checking and support for bitwise operations (`&`, `|`, `^`, `~`, `<<`, `>>`), increment/decrement (`++`, `--`), and modulo (`%`).

  * **Floating-Point Numbers (`double`)** — 64-bit IEEE 754 floating-point numbers with automatic type promotion in mixed arithmetic and overflow protection (`std::isfinite`).

  * **Characters (`char`)** — single-byte character type supporting codes `0..255`, arithmetic shifts (`'a' + 1` -> `'b'`, `'c' - 'a'` -> `2`), repetition into strings (`'*' * 5` -> `"*****"`), and conversion to numeric code in operations with `double`.

  * **Strings (`ObjectRef` -> `std::string`)** — heap-allocated strings with concatenation (`+`, including mixed numbers and characters), repetition (`*`), lexicographical comparison (`<`, `<=`, `>`, `>=`, `==`, `!=` by content), length retrieval (`length(s)` / `s.size()`), character-level read/write, and indexed increment/decrement (`s[i]`, `s[i]++`, `++s[i]`).

  * **Booleans (`true` / `false`)** — compiled to `1` and `0`; conditionals and logical operators (`&&`, `||`, `!`) support short-circuit evaluation, truthiness checks (`is_truthy`) for all types (`0`, `0.0`, `'\0'`, empty string `""`, and empty array `[]` are falsy; struct instances are always truthy), and normalization of `&&`/`||` results to `int32_t` (`0` or `1`).

  * **Heterogeneous Dynamic Arrays (`ObjectRef` -> `std::deque<Value>`)** — heap-allocated dynamic lists/deques created via literals `[a, b, c]`, capable of storing elements of any supported types simultaneously, including nested and cyclic arrays. Array comparison (`==`, `!=`) is performed by reference.

  * **Structs (`ObjectRef` -> `Instance`)** — top-level user-defined data types declared with `struct TypeName { field1; field2; }` (without type annotations, methods, or a trailing semicolon after `}`). Instances are heap-allocated objects storing a `type_id` and a `std::vector<Value>` of fields (all initialized to `0` on allocation) and are created via `TypeName { field = value; }` blocks (each field initializer ends with `;`; omitted fields remain `0`, and empty `TypeName{}` blocks are allowed).

    * **Field access & scoping:** fields are read and written via dot notation (`.field`), supporting postfix chaining (e.g., `arr[0].field`), compound assignments (`p.x += 5`), and prefix/postfix `++`/`--` (`++p.x`, `p.x++`). Forward references to structs are supported. Variable, parameter, and function names cannot collide with declared type names.

    * **Semantics:** equality comparison (`==`, `!=`) is performed by reference (`ObjectRef`); ordering comparisons (`<`, `<=`, `>`, `>=`), arithmetic operators, indexing (`[]`), methods (`TypeKind::Struct`), and casts to `int`/`double`/`char`/`string` are not supported (class methods are not implemented yet).

    * **Truthiness, length, and formatting:** always truthy (`bool(obj)` evaluates to `1`); `length(obj)` (`LEN`) returns `1`; printed as `TypeName{field1: val1; field2: val2}` (cyclic struct references are printed as `{...}`).

* **Container Methods and Copying:**

  * **Common methods (strings and arrays):** `size()`, `empty()`, `front()`, `back()`.

  * **String methods:** `find(char | string)` (returns the index of the first occurrence or `-1`). String methods do not mutate the string.

  * **Array methods:**

    * insertion and removal: `push_back(val)`, `pop_back()`, `push_front(val)`, `pop_front()`, `insert(idx, val)`, `erase(idx)`, `clear()`, `resize(n)`;

    * search: `find(val)` (returns the index of the first occurrence or `-1` using `values_equal`).

    * Method chaining is supported, e.g., `a.clear().push_back(42).front()`.

  * **Copying (`copy(x)`):** creates an independent copy of a string, or a shallow copy of an array or struct instance on the heap (primitives are returned unchanged).

* **Type Casting and Input:**

  * Explicit type casts: `int(x)`, `double(x)`, `char(x)`, `string(x)`, `bool(x)`.

  * Interactive input with an optional prompt: `input("...")` / `input`, `input_char("...")` / `input_char`, `input_str("...")` / `input_str`.

* **Functions and Scoping:**

  * User-defined functions (`func`), nested, recursive, and mutually recursive calls, and implicit return of `0` when `return` is omitted.

  * Strings, arrays, and struct instances are passed by reference (`ObjectRef`), while primitives (`int32_t`, `double`, `char`) are passed by value.

  * Isolated local stack frames for parameters and local variables inside functions (parameters shadow global variables with the same name).

* **Memory Model:**

  * **Operand Stack (`stack`)** — used for expression evaluation, argument passing, and function return values.

  * **Global Memory (`variables`)** — 1024 slots for global variables and heap object references.

  * **Local Variables Stack (`locals_stack`) and Frame Pointer (`fp`)** — contiguous stack of function call frames: `ENTER` reserves slots for parameters and local variables on entry, and `RET` automatically releases the frame on exit.

  * **Heap (`heap`)** — dynamic allocation for strings (`PUSH_STR`, `INPUT_STR`, `COPY`, `+`/`*`/`TO_STR`), arrays (`BUILD_ARRAY`, `COPY`), and struct instances (`NEW_OBJ`, `COPY`) via a unified `ObjectRef` handle with bounds checking on indexed access.

  * **Type and Field Metadata (`typeInfos`, `fieldNames`)** — stores type names, kinds (`TypeKind::Struct`), field names, and `name_to_slots` maps (`field_id` -> field slot index) used for `Instance` allocation, field resolution, and printing.

  * **Call Stack (`call_stack`)** — stores return frames (`return_ip`, `prev_fp`) to restore execution flow and the base address of local variables.

* **Safety and Error Handling:**

  * Compile-time checks for structs and symbols: top-level-only `struct`/`func` declarations, no methods or duplicate fields in structs, rejection of unknown types/fields and field reinitialization, name-conflict checks between types/functions/variables/parameters, and `UINT16_MAX` caps on declared types and interned field names.

  * Strict overflow and underflow checks on the operand stack, local stack, heap, and call stack, plus `uint16_t` operand range validation in the assembler (`NEW_OBJ`, `CALL_METHOD`).

  * Protection against 32-bit signed integer overflow (`ADD`, `SUB`, `MUL`, `DIV`, `MOD`, `NEG`, `INC`, `DEC`), character code overflow outside `0..255`, and division by zero.

  * Protection against infinite recursion when printing cyclic arrays and structs (printed as `[...]` / `{...}`, max depth is 100).

  * Validation of jump targets (`JMP`, `JZ`, `JNZ`, `CALL`), array/string bounds, variable indices, `type_id`, `field_id`, field existence on the target type, and struct field count/slot bounds with descriptive `std::runtime_error` exceptions.

### Struct Example

```text
struct Point {
    x;
    y;
}

p = Point {
    x = 10;
    y = 20;
};

p.x += 5;
print p;        // Point{x: 15; y: 20}
print "\n";

q = copy(p);
q.y = 99;
print p.y;      // 20
```

## Instruction Set (OpCodes)

| Category | Instructions | Description |
| ----- | ----- | ----- |
| **Stack & Literals** | `PUSH`, `PUSH_DOUBLE`, `PUSH_CHAR`, `PUSH_STR`, `POP`, `DUP`, `DUP2`, `SWAP`, `SWAP3` | Push constants (`int32`, `double`, `char`, `string`) and manipulate the operand stack |
| **Arithmetic** | `ADD`, `SUB`, `MUL`, `DIV`, `MOD`, `NEG`, `INC`, `DEC` | Polymorphic arithmetic, increment/decrement, string concatenation and repetition with overflow checks |
| **Bitwise Operations** | `BAND`, `BOR`, `BXOR`, `BNOT`, `SHL`, `SHR` | Bitwise AND, OR, XOR, NOT, and bit shifts for 32-bit integers |
| **Comparison & Logic** | `LT`, `LE`, `GT`, `GE`, `EQ`, `NE`, `AND`, `OR`, `NOT` | Logical operations and comparisons for numbers, characters, strings, and array/struct references |
| **Global Memory & Heap** | `LOAD`, `STORE`, `GET_INDEX`, `SET_INDEX`, `BUILD_ARRAY` | Global variable access, string/array indexing, and dynamic array creation on the heap |
| **Structs & Objects** | `NEW_OBJ`, `GET_FIELD`, `SET_FIELD` | Allocate a struct instance (`uint16_t type_id` operand) and read/assign fields (`field_id` on the operand stack) |
| **Local Memory (Functions)** | `ENTER`, `LOAD_LOCAL`, `STORE_LOCAL` | Function frame allocation and local variable access |
| **Built-ins & Methods** | `LEN`, `COPY`, `CALL_METHOD` | String/array/struct length and copying, and method dispatch (`MethodID`) |
| **Type Casting** | `TO_INT`, `TO_DOUBLE`, `TO_CHAR`, `TO_STR`, `TO_BOOL` | Value conversion between `int`, `double`, `char`, `string`, and `bool` |
| **Control Flow** | `JMP`, `JZ`, `JNZ`, `CALL`, `RET`, `HALT` | Unconditional/conditional jumps, function call/return, and VM halt |
| **I/O** | `PRINT`, `INPUT`, `INPUT_CHAR`, `INPUT_STR` | Print any value (including nested and cyclic arrays/structs) and interactive prompted input |

## Build and Run

The project supports building with **CMake** and **Visual Studio** (compatible with MSVC, GCC / MinGW, and Clang).

### Requirements

* A compiler supporting **C++20** or newer

* **CMake** `3.16` or higher

### Build Instructions

```bash
# 1. Clone the repository
git clone [https://github.com/ermoskonikita/GhooooouldozerLanguage.git](https://github.com/ermoskonikita/GhooooouldozerLanguage.git)
cd GhooooouldozerLanguage

# 2. Configure and build
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

# 3. Run
cd build
./VirtualMachine                  # Runs code.txt by default
./VirtualMachine path/to/file.txt # Or a specified script file
```
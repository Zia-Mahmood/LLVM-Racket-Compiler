# 🧩 LLVM Racket Compiler

The **LLVM Racket Compiler** (LLRacket) is a lightweight compiler for a subset of the **Racket** language, built using **C++** and **LLVM**.  
It implements a full compiler pipeline — from lexing and parsing of S-expressions to LLVM IR code generation and JIT execution.

---

## 🚀 Features

- **Lexical Analysis** — Custom lexer recognizing Racket tokens and S-expressions  
- **Parsing** — Recursive descent parser generating a typed Abstract Syntax Tree (AST)  
- **Semantic Analysis** — Symbol tables and type checking  
- **LLVM IR Code Generation** — Translates AST nodes into LLVM IR using the C++ API  
- **Optimizations** — Constant folding, redundant computation elimination  
- **Runtime Support** — Basic I/O and arithmetic via `tools/runtime`  
- **Testing Suite** — Extensive `.rkt` test files for expressions, conditionals, tuples, functions, loops, and static typing

---

## 🧱 Project Structure

```plaintext
llracket/
│
├── include/llracket/
│   ├── AST/           # Abstract Syntax Tree definitions
│   ├── Basic/         # Token kinds and diagnostics
│   ├── Lexer/         # Lexer and token interfaces
│   ├── Parser/        # Parser logic
│   ├── Sema/          # Semantic analyzer
│   ├── CodeGen/       # LLVM IR generation
│   └── Passes/        # Optimization passes (e.g. RCO)
│
├── lib/               # Implementation files for each module
│
├── tools/
│   ├── driver/        # CLI driver (LLRacket.cpp)
│   └── runtime/       # Runtime support in C
│
├── tests/             # Racket source & output tests
│   ├── my_test_Lif/   # Conditional expression tests
│   ├── my_test_Ltup/  # Tuple operation tests
│   ├── my_test_Lfun/  # Function definition tests
│   ├── my_test_Lwhile/# Looping construct tests
│   ├── my_test_Lvar/  # Variable and scope tests
│   └── int/           # Integration-level tests
│
├── CMakeLists.txt
├── .clang-format
├── .clang-tidy
└── .gitignore
````

---

---

## ⚙️ Setup and Build Instructions

### 🔧 Prerequisites

Ensure the following are installed on your system:

* **LLVM 20.x** and **Clang 20.x**
* **CMake ≥ 3.20**
* **Ninja Build System**
* **Python 3**

### 🏗️ Build the Project

1. **Configure the Project**
   Run the following command from the project root to configure the build using Ninja:

   ```bash
   cmake -G Ninja \
     -DCMAKE_BUILD_TYPE=Debug \
     -DCMAKE_C_COMPILER=/path/to/clang \
     -DCMAKE_CXX_COMPILER=/path/to/clang++ \
     -S . -B build
   ```

   *(You may create the `build/` directory manually if not already present.)*

2. **Build the Compiler**

   ```bash
   cmake --build ./build
   ```

   The compiled binary will be placed in:

   ```
   ./build/bin/llracket
   ```

---

## 🧠 Usage

### Run the Compiler

Compile and run a `.rkt` program:

```bash
./build/bin/llracket tests/int/01.rkt
```

### Generate LLVM IR

Emit LLVM IR without executing:

```bash
./build/bin/llracket tests/int/01.rkt --emit-ir > output.ll
```

### Run All Tests

Use the integrated testing system:

```bash
cd build
ninja check
```

You can also run your own scripts from the `tests` directory:

```bash
python3 tests/my_test_script.py
```

---

## 🧩 Example

**Input (`test.rkt`):**

```racket
(define (square x)
  (* x x))
(square 5)
```

**Generated LLVM IR:**

```llvm
define i32 @square(i32 %x) {
entry:
  %mul = mul i32 %x, %x
  ret i32 %mul
}

define i32 @main() {
entry:
  %call = call i32 @square(i32 5)
  ret i32 %call
}
```

---


## 🧮 Compiler Architecture

![alt text](./media/architecture.jpg)

---

## 🧪 Test Suite

The `tests/` folder includes:

* **Expression Evaluation** — `int/`, `my_test_Lvar/`
* **Functions and Lambdas** — `my_test_Lfun/`
* **Conditionals and Loops** — `my_test_Lif/`, `my_test_Lwhile/`
* **Tuples and Static Typing** — `my_test_Ltup/`, `static_type/`

Run all test cases automatically:

```bash
ninja check
```

---

## 📘 License

This project is licensed under the **MIT License**

---

## 👨‍💻 Author

**Zia Mahmood Hussain**
\
Passionate about compiler design, LLVM internals, and language tooling.
\
[LinkedIn](https://www.linkedin.com/in/zia-mahmood-hussain/) • [GitHub](https://github.com/Zia-Mahmood)


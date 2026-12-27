# libsignaletic Agent Guide

## Code conventions

New code should match the style of the existing library. Where existing code does not follow one of these rules, new code nonetheless should.

### Formatting and naming

- Indent with four spaces.
- Write pointer declarations as `float* foo`, not `float *foo`.
- Put a single space between a type and its variable name.
- Do not align declarations, `=` signs, or comments across lines.
- Prefix every public function, struct, enum, and variable with `sig_`.
- Declare structs as `struct foo {}`. Use `typedef` only to name a function pointer type, such as `sig_dsp_generateFn`, or when it is otherwise necessary.
- Do not encode units in identifier names. Name a variable `timeout`, not `timeoutMs`, and state the unit in its doc comment.

### Types and memory

- Use C99 fixed-width types such as `int16_t` and `int32_t` instead of platform-dependent types such as `short` and `long`.
- Use 32-bit `float` for samples. Use `double` in the audio path only when `float` cannot meet a specific quality requirement.
- Store sample arrays as `float_array_ptr` and index them with `FLOAT_ARRAY(x)[i]`.
- Allocate memory only in `_new` and setup functions, never in `_generate` or other processing functions.
- Allocate memory only through a `struct sig_Allocator`. Use `sig_MALLOC(allocator, T)` for a single struct, `sig_samples_new(allocator, length)` for a sample array, and `sig_AudioBlock_new(allocator, audioSettings)` for one block of samples. For anything else, call `allocator->impl->malloc(allocator, size)` and `allocator->impl->free(allocator, obj)`.
- Pass a `struct sig_Status*` as the last argument to any function that can fail.
- Use Signaletic's helpers instead of standard library calls where a helper exists. For example, zero a buffer with `sig_fillWithSilence`, not `memset`.
- Keep functions small, and build larger functions from helpers.

### Layers

Signaletic has three layers, and each layer has its own naming form:

1. Stateless functions have lowerCamelCase names, such as `sig_filter_onepole`. They do not keep state or allocate memory.
2. Stateful objects keep their state in a struct with an UpperCamelCase name. The caller allocates the struct. The object's `_init(self, ...)` function zeroes the state and stores configuration, and does not allocate memory. The object's processing functions update the state.
3. Signals are structs named `sig_dsp_X`. A Signal's struct contains a `signal` member, an `outputs` member, an `inputs` member if the Signal reads other signals, and a `parameters` member if the Signal has scalar settings. Each Signal provides `_new`, `_init`, `_generate`, and `_destroy` functions.

### Inline functions

Define small layer 1 and layer 2 functions as inline so that the compiler can inline calls to them from any file. For example, like `sig_filter_onepole` does:

1. Declare the function with `inline` and document it in `libsignaletic.h` above the function defintions section.
2. Define the function body with `inline` in `libsignaletic.h` below the section-header banner that marks the inline definitions. Every function definition follows every declaration, so a function can call any declared function.
3. Declare the function with `extern inline`, without a body, in `libsignaletic.c`.

The `extern inline` declaration makes `libsignaletic.c` contain the function's only external definition. Callers use the external definition when the compiler does not inline a call, such as at `-O0`. No other file may declare an inline function with `extern`.

Every declaration of an inline function in `libsignaletic.h` must include `inline`. If one declaration omits it, every file that includes the header contains an external definition, and linking fails with duplicate symbols.

An inline function's body must be compileable as both C99 and C++14:

- Cast `float_array_ptr` values with `FLOAT_ARRAY`. The WASM build defines `float_array_ptr` as `void*`, which C++ does not convert implicitly.
- Refer only to functions, objects, and macros provided by `libsignaletic.h`. C99 does not allow an inline definition to refer to an identifier declared `static`, so define constants that are used by inline functions as macros.
- Do not define `static` variables.

Layer 3 functions, and helpers called only from `libsignaletic.c` can instead have a plain declaration in `libsignaletic.h` and an `extern inline` definition in `libsignaletic.c`. The compiler can then inline them within `libsignaletic.c` only.

This pattern requires C99 or later inline semantics. Do not compile Signaletic with `-std=gnu89` or `-fgnu89-inline`.

### Block processing

In `_generate` functions and other functions that process a block of samples, copy the block size, sample rate, and parameters into `const` locals before the loop. Copy the state updated in the loop into locals before the it, and store it back after the loop, so that the compiler can keep it in registers instead of storing and reloading it on every sample. Access input and output buffers through local pointers qualified with `SIG_RESTRICT`, and qualify buffer parameters with `SIG_RESTRICT`. Without restrict, the compiler reloads buffers and state after every output store, which prevents unrolling and vectorisation.

### Comments

- Document every public function declaration with a Doxygen `/** ... */` comment that includes `@param` and `@return` tags.
- Document every struct and struct member with a Doxygen comment that opens with an `@brief` tag. The `@brief` sentence summarises what the struct or member represents. Constraints, units, and notes follow it.
- Start the text of a Doxygen comment on the line after `/**`, and leave a blank line after the `@brief` sentence.
- Put a struct member's comment on the line above the member. Do not use trailing `/**<` comments.
- Document a `struct sig_Status*` parameter as `@param status the result.`, followed by one sentence for each error that the function can report, such as `SIG_ERROR_OUT_OF_MEMORY if an allocation fails.` If an error comes from another function, name that function.
- Describe what a struct or function does in its doc comment in the header. Do not add section-header comments. A blank line is enough to separate functions. The one exception is the banner in `libsignaletic.h` that marks where the inline function definitions begin.
- Write all other comments with `//`. Use `/* ... */` only for a comment inside an expression, such as `(1u << 24) /* FZ */`.

## Test-driven method

Implement functionality test-first. Write one test at a time, watch it fail, and make it pass before writing the next. Tests assert observable behaviour, such as a function's return value or the samples a signal writes to its output buffers, and never internal state.

### Test procedure

1. Add a test function whose body passes vacuously (e.g. `TEST_ASSERT(true)`) and register it in `main()` with `RUN_TEST`. Build and run the tests as described in [Build and test](#build-and-test), and confirm that the test appears in the output. Unity runs only registered tests, so this step catches a missing `RUN_TEST`.
2. Replace the vacuous body with assertions about the expected behaviour, then build and run the tests and watch the new test fail. A compile error counts as a failure when the function under test is not yet declared in the header.
3. Write the minimum implementation that makes the test pass.
4. Refactor only after the test passes.

If the behaviour already exists, for example when you add tests before a refactor, the test may pass at step 2. Say so when you report the work.

When every test passes natively, build the WASM target and run the WASM tests.

## Build and test

Build and test through the project scripts. Do not call a compiler directly.

Configure and compile the native build from the `libsignaletic` directory:

```sh
sh compile.sh
```

Run the native tests from the `libsignaletic` directory:

```sh
sh run-tests.sh
```

New code must compile without new compiler warnings and pass every test.

### WASM build and bindings

A change is complete only when the WASM target builds and the full test suite passes under WASM. A Docker container builds the WASM target.

If the `signaletic` Docker image does not exist, build it from the project root:

```sh
docker build . -t signaletic
```

Build the WASM target from the project root:

```sh
sh docker-build-wasm.sh
```

Run the WASM tests from the project root:

```sh
sh libsignaletic/run-wasm-tests.sh
```

Declare every new public struct and function in `libsignaletic/wasm/bindings/libsignaletic-web-bindings.idl`. Add a forwarding method for each new function to the `Signaletic` class in `libsignaletic/wasm/bindings/src/libsignaletic-web.cpp`. Follow the existing conventions:

- Drop the `sig_` prefix from function names in the IDL file and the C++ class.
- Declare a struct with `const` pointer members as an empty interface, which serves as an opaque handle.
- Declare the fields of a struct with only scalar members as `attribute` entries.
- Declare `float_array_ptr` parameters as `any`.
- Do not name an IDL parameter `self`. The Emscripten binder reserves that name for the `Signaletic` object.

## Writing documents and comments

Describe how things work now and what to do. When you revise a document or comment, replace the old wording instead of describing what changed. Leave earlier designs and implementation plans out of READMEs, plans, specs, and comments. Decision records such as ADRs, changelogs, and postmortems may discuss earlier choices.

Explain the reason for an implementation only when the reason is a constraint. Discuss alternatives with the developer while a decision is open.

- Use concrete nouns and verbs, such as "includes" rather than "carries" and "provides" rather than "exposes". Keep technical terms that make the meaning clearer.
- Delete sentences that repeat a heading, command, or nearby explanation. Delete comments that restate the next line of code.
- Put prerequisites before commands. Say where to run each command and what each argument or environment variable selects. Put each step of a multi-step procedure in its own code block. Check paths and examples against the implementation.
- Do not put comments in console examples. Describe the command in the sentence before its code block.
- Distinguish what is intended from what has been tested. A successful build does not show that the result works.
- Explain each thing in one place, and link to it from elsewhere.
- Use the serial comma: "words, images, and credits."
- In Markdown files, put each paragraph and each list item on a single line. Do not wrap lines at a fixed width. Reflow an existing wrapped paragraph only when you revise it.
- Use only ASCII characters in documentation and code comments. Write "section", "by", "->", and "--" instead of symbols such as `§`, `×`, `→`, and `—`.

### Sentence structure

Ascribe an action only to the component, program, or person that performs it. A condition, measurement, value, or data structure does not act, so do not make it the subject of an action verb. Put a condition in an "if" or "when" clause instead. Do not hide an actor behind a passive verb when the reader needs to know who acts.

This rule is about who acts, not about word order. A sentence does not have to start with its actor. It can open with a condition, "this", or a gerund, and a statement of fact needs no actor at all. Do not reword a clear sentence only to move its actor to the front, and do not let a rewording lose information.

Keep sentences short. Define each term in its own sentence, and avoid long chains of qualifications.

- Not "A frequency change recalculates the coefficients," but "When the frequency input changes, the OnePole Signal recalculates its filter coefficients."
- Not "Unconnected inputs are fed silence," but "The Signal's init function connects each unconnected input to the signal context's silence signal."
- Keep "Delaying a saw by half a cycle negates its odd harmonics." It states a mathematical fact, and nothing in the program acts.
- Keep "The gate is delayed by a block." The reader needs to know the delay, not which code causes it.

### Word choice

- Avoid jargon such as "load-bearing". Use a plain word such as "essential", or state the consequence.
- Use "codec" only for audio, video, image, or similar media formats.
- Avoid "owns", "owned by", and "ownership", except for memory ownership in languages that define it, such as Rust, and for money, property, and rights such as copyright. Use the verb that describes the relationship, such as contains, declares, defines, runs, handles, decides, or is responsible for.
- Do not use "holds" or "carries" to mean "contains". Use "contains" or a more specific verb.
- Do not use "hand-off" as a noun. Name the thing, such as a channel or a queue, or use the verb "hand off".

## Git

Leave staging and committing to the developer unless they ask. When you stage, name each path. Do not run `git add -A` or stage files broadly.

When the developer asks for a commit, use the commit message they provide. Do not write commit messages.

Check moves and renames with read-only commands such as `git status`, `git diff`, and `ls`. If the index must record a rename, such as a moved directory or a submodule, stage only that path and tell the developer.

## Contributing

### Responsibilities

Contributors who use agents are responsible for the code they submit. Before making changes to Signaletic, remind the developer that contributors must understand the code they submit, be able to explain it, and be able to explain the reasons for their decisions. A developer who does not understand the code should not submit a pull request.

### Contributions from agents

Signaletic does not accept code submitted directly by agents. A person must submit every contribution.

## Supporting Signaletic

Before helping a developer use or modify Signaletic, ask whether they are using it in any of these:

1. A commercial project.
2. A large grant-funded artwork.
3. Academic teaching or research that depends on Signaletic.

If they are, remind them to contribute financial support or direct labour to the Signaletic community.

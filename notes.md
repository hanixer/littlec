Next constructs:
* VVV Literals
* VVV Arithmetic operations
* VVV AND/OR operations (short-circuit)
* VVV Comparison operations
* VVV Increment/Decrement operations
* VVV Assignment
* VVV Comma
* VVV Return
* VVV Equality
* VVV While loop
* VVV Break
* VVV Continue
* VVV Do while loop
* VVV For loop
* VVV Ternary operator
* VVV Local variables
* VVV Function declaration and call
* VVV Pointers
    * VVV Pointer arithmetic
* Arrays
    * Multi-dimensional arrays...
* Add some other primitive types
    * char
    * void
        * void pointer
        * void return type
* Structs
* Strings
* Source locations
* Global variables
* Call external functions
* Floating-point computations
* Type conversions
* Local variables with the same name in different scopes.
* sizeof

## New representation

### Register allocation

So let's work on register allocation.

First, liveness analysis. It should return, for each instruction, a set of locations that are live after this instruction. This can be a parallel list for instruction list. Or it can be just an array. Than we need to store instruction index. Or something like that. We can use a map for it. But what might be a key for insturctions? Their index. Array is best. Each instruction can store an index. Before doing any kind of analysis, we can number instructions. IT should be very simple.

How to represent a set of locations? Locations is either:
- variable
- stack location
- register

Variables are limited, registers too. But what about stack locations? Looks like the number of stack locations can be determined by the register allocation algorithm. So there is a cyclic dependency. So we don't know before hand the limiting number.

How to represent a set of locations? It should be small mostly, there are many instances of it, and it is modified frequently.

If we use bitsets, we should find a way of converting a variable to an integer. 
How to do this?

Or we can use a bunch of hash tables. There will be a lot of them. For each instruction in a function. Of course, we then will throw theme away. And keep only what we need. Probably?

Started implementing liveness analysis. Decided to try the bitset approach. Added a u64 field for KeyValuePair for the hashmap.


### Store by pointer 

Working on StorePointer.
First, we store destination address in rax.
Then, we need to read the value and store it in rcx, so we can pass it via indirection in rax.
But how to do this store in rcx? The issue is that the value can have different sizes and we need to do conversions in some cases.

I don't know how to do conversions in such cases. Can we just leave it alone?

I don't want to spend a lot of time on working on instruction selection, register allocation. I want more to work on some other optimizations.
That means I can make instruction selection really simple. And not bother with effective usage of registers.
I can block some of the registers for such use. For example, we can use rcx for storing address of things that we want to write, rdx for reading from, rax as intermediate register.

How would it look like if I do casts in IR (Stmt)?
$t1 = cast someValue
store_pointer p1 $t1

So, we need either 
do those conversions in IR and make some form of register allocation,
or
do those conversions when converting from IR to Machine when we still have type and size info.


### Passing arguments

Now we can pass arguments. But looks like we overwrite the return address on the stack
at some point.
Done: we needed to calculcate call frame size correctly.

Next: move parameters to stack locations.

### Addressing modes

```
[base] 
[disp32] 
[base + disp8] 
[base + disp32] 
[base + (index * s)] 
[base + (index * s) + disp8] 
[base + (index * s) + disp32] 
[(index * s) + disp32] 
```

I started thinking about changing internal data structures. Introduce new intermediate
representation, something like AsmInstr. I think it should be easier to work with this'
structure, because now I need to do very similar manipulations manually, like transfering
data from memory to memory. The data should go through a register in this case,
and I should always remember about that, even in more complex structures, like array accesses.

I want to add register allocation, too, because I think it should simplify the implementation.

Example

```
a[i] = b;
---
store base:a index:i value:b
---
mov 
```

LLVM uses this

```
%2 = load i32*, i32** %a.addr, align 8
%3 = load i32, i32* %i, align 4
%idxprom = sext i32 %3 to i64
%arrayidx = getelementptr inbounds i32, i32* %2, i64 %idxprom
%4 = load i32, i32* %arrayidx, align 4
```

How to convert this

```
%0 = load i32, i32* %b.addr, align 4
%1 = load i32*, i32** %a.addr, align 8
%2 = load i32, i32* %i.addr, align 4
%idxprom = sext i32 %2 to i64
%arrayidx = getelementptr inbounds i32, i32* %1, i64 %idxprom
store i32 %0, i32* %arrayidx, align 4
```

to that

```
mov     edx, dword ptr [rbp - 16]
mov     rax, qword ptr [rbp - 8]
movsxd  rcx, dword ptr [rbp - 12]
mov     dword ptr [rax + 4*rcx], edx
```

## char type

With the introduction of the char type we are going to need a lot of conversions.

In the machine code, operands should have the same size, unless there is a literal.

We don't have a good and general register allocation now, so looks like we will
need to do conversions in code generation, not in IR creation.

```
int a;
char c;
int b = a + c;
```

```
$t = convert c int
b = a + $t
```

```
movxsd eax, byte ptr [rsp + off]
mov dword ptr [rsp + off2], eax
mov eax, dword ptr [rsp + aoff]
add eax, dword ptr [rsp off2]
```

## Pointer operations

* `p + i`
* `p - i`
* `ar + i`
* `p1 - p2`

Pointer difference is limited. The first operand can be only a pointer for now (not array), 
the second one can be both pointer and array.

### Address-of operator

I want to implement this form of address-of operator: `&a[i]`.

## Arrays

What do we need to add?
* VVV Array type: element type and size.
* VVV Array access expression: a[ind]
* VVV Conversion from array to pointer.
* VVV Different array initialization syntaxis.
* Support array types in functions.

### Pointer arithmetic with arrays

We need to add type (auto) conversion to support this case: `p + i` 
where p is pointers and i is an 32 bit integer variable.
Clang stores the converted value in a register,
but I think it would be easier to store it on the stack.

```
movsxd rax, dword ptr [rsp + iOffset]
mov qword ptr [rsp + tempOffset], rax
mov rax, qword ptr [rsp + pOffset]
add rax, qword ptr [rsp + tempOffset]
```

I introduced ConvertType stmt. It has target and destination type.
But that does not quite work. I convert int (32) type to the pointer type.
Actually, this should be int 32 to int 64 conversion.
Instead of using types we can try to use a different data.
For example, we can use "signess" (signed/unsigned) and type size.
But this won't work for other types, like floats, int -> pointer conversions.

It looks like at this point we should add other int types, at least int64.

Problem: when we increment pointer we should change it like this: elementSize * number, not just number.

```
movsxd rax, dword ptr [rsp + iOffset]
mov qword ptr [rsp + tempOffset], rax
lea rax, qword ptr [rsp + pOffset + pointeeSize * rax]
mov rax, qword ptr [rsp + pOffset]
add rax, qword ptr [rsp + tempOffset]
```

I will not use type conversion in the case of `p + i` operation. I will convert this 
during assembly writing phase by using movsxd, as with most array operations.

```
movsxd rax, dword ptr [rsp + iOffset]
mov rcx, qword ptr [rsp + pOffset]
lea rax, qword ptr [rcx + rax * 4]
mov qword ptr [rsp + qOffset], rax
```

Suppose, I have two stmts:

$t = convert i
q = p + $t

How can I avoid using stack for $t variable and just move it to the register?

We need to consider both stmts at the same time. If this is a temporary var,
it will used only in one stmt.


### Different store operations

Things that can be done today???

There can be many different things on the left side of assignment:
* Local/global variables
* Pointer dereferences
* Array element access
* Struct field access

Starting from pointer we started to have an issue where we need to add a separate
"store" case for each type of LHS.

What are operations and statements related to pointers at this point?
* Store by pointer.
* Address-of operation.
* Dereference operation.

Perhaps, the easiest thing here would do the copy of this thing for arrays:
* Store in array element.
* Get array element.

So, we need to convert this form:

```
base[index] 
```

to this

```
dword ptr [rsp - varoffset + index * 4]
```

The case where the index is a literal is easy. We can just calculate it 
in compile time and pass to assembly.

The case with a local variable index is a bit harder.
We need to compute that index.
We need to fetch it from the stack and put the register.
We can also multiply the register by the element size.
Or, we can pass the size to the instruction itself.

How can we translate this?

```
a = ar[i];
```

```
mov eax, dword ptr [rsp - 36]
movsxd rcx, dword ptr [rsp - 32]
mov dword ptr [rsp - 40 + 4*rcx], eax
```

Next one:

```
ar[i] = *p;
```

```
mov rcx, qword ptr [rsp - 40]
mov eax, dword ptr [rcx]
movsxd rcx, dword ptr [rsp - 36]
mov dword ptr [rsp - 16 + 4*rcx], eax
```


For now, we use rax as an intermediate storage for general computation. 
rcx as intermediate for store operation via pointer.
Can we take another register for array operation?
Can we re-use rcx for this purpose?

### Array beginning

Where should I start?
Let's start from parsing array type and propagating it to the IR.

How do I represent array access in IR?
The result of array access is a pointer.
We need a base pointer, index, and element size.
LLVM also add the array size if it is known, but I won't add that. I don't plan to add bounds checks.
So this is going to be a Stmt with destination.


## Basic pointers work.
Next I need to figure out how to do operations with different sizes more logically.
I will try to pass operation size to Stmt.
I want to reduce the number of hashtable searches for variables.
Can we add size and offset to operands?
Offsets are platform-specific implementation details. Of course, I do platform-specific things in some places for TAC, but it would be better to avoid this whenever possible.
For starters, we might assume that user is very smart and won't use operands of different sizes. 
Later, we will add automatic conversions for pointer operations.

I added sizes for assignment statements.
Next, we need to add it for compare.
Also, think about other statement kinds that might need size.

Types
We need to support types. Otherwise, we don't know the type of the expression after
derefencing. We may need to create a temporary variable for storing the dereference result.
Thus, knowing whether the deferencable expression is pointer is not sufficient.
We also need to know whether the pointee is a pointer or not.
So, the next step is to add support for types.
For starters, the only type that we'll have are integers and pointers to integers or to
pointers.

Alignment
How can we handle alignment for variables?
What information do we need for alignment?
    a = b + c
To determine the alignment of a, we need to know the alignment of b and c.
If we save information about b & c.
We need to know whether this is a pointer or not.


What next?
Pointers, arrays, other types (char), structs?
Let's start from pointers...



Change function frame structure
In the prolog, it should be
sub rsp, howmuch
....
add rsp, howmuch
ret

at least 4 slots for parameters, stack parameters, local vars.

clang saves registry parameters into locations, that are closer to rsp, not "home" slots.

We need to find a function with the biggest number of arguments. This will allow as to determine
frame size.

They pack 32-bit values compactly.
They do align stack size.


Temp vars for increment
We want to not produce unneded temp vars for increments in loops.
Perhaps, we can pass no resultVar to visitExpr for increments, when we don't need it.
Then we will realize we don't need to create a temp.
But how do we decide when to create a variable? For example, (i++) + a.
It does not make sense to create temp var for each binop subexpression.
We can pass usedAsExpr.


Temp vars
For some expressions, we are producing a lot of temporary variables.
A possible way to reduce the number of temporaries is to pass resulting
variable to visitExpr.



Unimplemented binary operations (and their single correspondent operations):
* `%=`
* `<<=`
* `>>=`
* `&=`
* `|=`
* `^=`

Testing
There will be a test directory. It will contain a single-file programs. The test suite will run each file in the directory. Before running tests, build the compiler. Then, for each file, compile the program with our compiler, run the program, save the output, run the main compiler, run the program, compare the output.

For test suite, we can use powershell, python, or C.

* Build our compiler.
* For each file:
	* Compile it with our compiler.
	* Run the program.
	* Save the output.
	* Compile it with the main compiler.
	* Compare the output.

For now, we cannnnot specify source file, assembly output, and executable output paths in our compiler. We should add this in order to run tests.

## External test suits

https://github.com/c-testsuite/c-testsuite/tree/master

GCC Torture Tests

## Sample programs to compile

* N-body simulation.
* Mandelbrot set.
* Fast Fourier transform.
* Simple ray tracer.
* Rosetta code.

Real-world:

* SQLite
* The GNU Core Utilities 
* 

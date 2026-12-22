# tstl
tstl is a "data-oriented" C++23 replacement of a subset of features in the C++ standard library.

It's a learning project based on the experiences we (well, mostly I) had when writing the [Farfocel](https://github.com/Farfocle/farfocel) game engine (which we must rewrite someday).  
This means the features and style of this is catered towards game (engine) development,
however, it's still meant to be useful in general use.  
There might be an abundance of modern C++ features as I also use this to learn those.

This is only a sketched initial idea, which will be updated or maybe even fully rewritten down the road, once
it fully clarifies in my mind.

## Overview
#### Allocators & memory
Most of data in a game can be grouped: per frame, per level, per function call... tstl is heavily based 
on arena allocators, where data is grouped by lifetime, and each group gets an allocator suited for it.

#### Allocator model
The allocator design is heavily inspired by the model found in Odin and Jai, and leans away from the BDE-style polymorphic allocators
we had in [Farfocel](https://github.com/Farfocle/farfocel).

An allocator in tstl is a small value made of two pointers: one to a *procedure* that knows *how to allocate* 
(arena, pool, heap...), and one to the specific allocator instance. 
A single procedure handles every request through a *mode*: allocate, free, resize (moving the block if needed), 
resize in place, free everything, and root (report which allocator the memory really comes from). Every allocator 
supports all of them, only freeing everything is optional.

#### Types of allocators:
- **Fixed buffer** hands out memory from a buffer you provide.
- **Arenas** reserve a large range of virtual address space up front and hand out memory by moving
a cursor (bookmark) forward. Freeing everything moves the cursor back. The range doesn't move, so pointers stay
valid and the arena itself grows without copying. The most recent block can also grow in place; growing an older one 
copies it to the end.
- **Scratch arenas** exist per thread for temporary variables inside functions etc. They are rewound 
at the end of the scope.
- **Pools** hand out fixed-size slots and free them individually, without fragmentation.
- **Heap** wraps the C allocator for data whose lifetime doesn't fit any group. It's the initial default 
in the *context*.

#### Context
The context is for supplying defaults.  
Each thread has a context holding the default allocator and a temporary one. Functions that return new memory
take an allocator parameter which defaults to the context. The context can be replaced for a scope.

#### Containers
A container owns its memory and remembers its allocator. Moving it moves the allocator along with the memory, and copying
is always explicit, through `clone`. Data lives in flat arrays, and algorithms are free functions over a `view` 
(a pointer and a length).

#### Errors
There are no exceptions. A bug in the calling code is an assert, a state the program can't continue from is a panic, and an 
expected failure is a returned value. Functions that allocate panic when they run out of memory, and those
starting with `try_` return the error instead.

### Inspirations and resources:
See [resources.md](resources.md).

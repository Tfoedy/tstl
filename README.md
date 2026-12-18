# tstl
tstl is a "data-oriented" C++23 replacement of a subset of features in the C++ standard library.

It's a learning project based on the experiences we (well, mostly I) had when writing the [Farfocel](https://github.com/Farfocle/farfocel) game engine (which we must rewrite someday).  
This means the features and style of this is catered towards game (engine) development,
however, it's still meant to be useful in general use.

This is only a sketched initial idea, which will be updated or maybe even fully rewritten down the road, once
it fully clarifies in my mind.

## Overview
#### Allocators & memory
Most of data in a game can be grouped: per frame, per level, per function call... tstl is heavily based 
on arena allocators, where data is grouped by lifetime, and each group gets an allocator suited for it.

#### Allocator model
The allocator design is heavily inspired by the model found in Odin and Jai, and leans away from the BDE-style polymorphic allocators
we had in [Farfocel](https://github.com/Farfocle/farfocel).

An allocator in tstl is a small value made of two pointers: one to a *procedure* that knowns *how to allocate* 
(arena, pool, heap...), and one to to the specific allocator instance. 
A single procedure handles every request through a *mode*: allocate, free, resize in place, resize by moving, 
free everything and query (report which of these is supported by the allocator).

#### Types of allocators:
- **Arenas** reserve a large range of virtual adress space up front and hand out memory by moving
a cursor (bookmark) forward. Freeing everything moves the cursor back. The range doesn't move and the pointer stay
valid. Growth never copies.
- **Scratch arenas** exist per thread for temporary variables inside functions etc. They are released 
upon the end of the scope.
- **Pools** hand out fixed-size slots and free them individually, without fragmentation. Long-lived objects
are referenced through *handles*.
- **Heap** or **new & delete** wraps the system allocator for data whose lifetime doesn't fit any group
and is currently the default in the *context*.

#### Context
The context is for supplying defaults.  
Each thread has a context holding the default allocator and a temporary one. Functions that allocate
take an allocator parameter which defaults to the context. The context can be replaced for a scope.

**To be expanded**.

### Inspirations and resources:
See [resources.md](resources.md).

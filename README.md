# Tfoedy's standard library
tstl is a "data-oriented" C++23 replacement of a subset of features of the *std*.

It's a learning project based on the experiences we had when writing the v1.0 of the [Farfocel](Fhttps://github.com/Farfocle/farfocel) game engine (v2.0 when?).  
This means the features and style of the library is catered towards game (engine) development,
however, it's still meant to be useful in non game-dev environment.

This is only a sketched initial idea, which will be updated or maybe even rewritten down the road.  

## Overview
#### Allocators & memory
Most of data in a game can be grouped: per frame, per level, per function call... tstl is heavily based 
on arena allocators, where data is grouped by lifetime, and each group gets an allocator suited for it.

#### Allocator model
The allocator design is heavily inspired by Odin and Jai, and leans away from the BDE-style polymorphic allocators
we had in the v1.0 of [Farfocel](Fhttps://github.com/Farfocle/farfocel).

An allocator in tstl is a small value made of two pointers: one to a *procedure* that known *how to allocate* 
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
The context is for supplying *reasonable* defaults.  
Each thread has a context holding the default allocator and a temporary one. Functions that allocate
take an allocator parameter which defaults to the context. The context can be replaced for a scope.

**To be expanded**.

### Inspirations and resources:
See [resources.md](resources.md).

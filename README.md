 ## Lab 2B: Shared Linked List Race Condition
 Demonstrates structural corruption in a linked list accessed by
 multiple threads without synchronization.
 Compile: `gcc -o list list.c -lpthread`
 Run (unsafe): `./list`
 Run (safe):   `./list safe`

 ## Lab 2A: Shared Counter Race Condition
 Demonstrates a race condition on a shared counter with multiple threads.
 Compile: `gcc -o counter counter.c -lpthread`
 Run (unsafe): `./counter`
 Run (safe):   `./counter safe`

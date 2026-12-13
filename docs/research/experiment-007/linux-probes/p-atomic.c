#include <stdatomic.h>
_Atomic int a; int get(void){return atomic_load(&a);}

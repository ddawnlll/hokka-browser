int lvl; int get(void){return __atomic_load_n(&lvl, 5);}

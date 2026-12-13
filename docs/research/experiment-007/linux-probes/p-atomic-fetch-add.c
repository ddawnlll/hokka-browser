int ended; int first(void){ return !__atomic_fetch_add(&ended, 1, 5); }

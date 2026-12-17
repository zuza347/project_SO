#include "cashier.h" 


int main(void) { 
    setup();
     cashier_open();
      run_cashier_loop();
       cashier_close();
        return EXIT_SUCCESS; 
}
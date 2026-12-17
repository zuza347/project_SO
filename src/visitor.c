#include "visitor.h"


int main(void){
    generate_profile();
    setup_visitor();
    run_visitor_cash();
    run_visitor_security();
    run_visitor_in();
    return EXIT_SUCCESS; 
}
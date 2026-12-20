#include "security.h"
 int main(void) {
    setup();
    security_open();
    run_security_loop();
    security_close();
    return EXIT_SUCCESS;
 }
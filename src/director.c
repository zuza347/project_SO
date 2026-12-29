#include "../libs/director.h"

int main(int argc, char* argv[]) {
    int max_days = 0; // Domyslnie: petla ciagla kolejnych dni do Ctrl+C (SIGINT/SIGTERM)

    if (argc >= 2) {
        char* endptr = NULL;
        long val = strtol(argv[1], &endptr, 10);
        if (endptr == argv[1] || *endptr != '\0' || val < 0 || val > 3650) {
            fprintf(stderr, "Uzycie: %s [liczba_dni: 0=petla nieskonczona, 1..3650]\n", argv[0]);
            return EXIT_FAILURE;
        }
        max_days = (int)val;
    }

    run_director(max_days);
    return EXIT_SUCCESS;
}


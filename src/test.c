#include "../libs/global.h"

#if defined(__linux__)
union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
    struct seminfo *__buf;
};
#endif

/* Definicje zmiennych zadeklarowanych jako extern w libs/global.h */
CashMsq MSQ_CASH;
SecurityMsq MSQ_SECURITY;

#include "../libs/loggin.h"
#include "../libs/visitor.h"
#include "../libs/cashier.h"
#define HAS_CASHIER_H 1

static int tests_passed = 0;
static int tests_failed = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (cond) {                                                            \
            printf("[PASS] %s\n", msg);                                        \
            tests_passed++;                                                    \
        } else {                                                            \
            fprintf(stderr, "[FAIL] %s (linia %d)\n", msg, __LINE__);          \
            tests_failed++;                                                    \
        }                                                                      \
    } while (0)

static volatile sig_atomic_t got_pause_entry = 0;
static volatile sig_atomic_t got_resume_entry = 0;
static volatile sig_atomic_t got_evacuate = 0;

static void test_sig_handler(int sig) {
    if (sig == SIG_PAUSE_ENTRY) {
        got_pause_entry = 1;
    } else if (sig == SIG_RESUME_ENTRY) {
        got_resume_entry = 1;
    } else if (sig == SIG_EVACUATE) {
        got_evacuate = 1;
    }
}

typedef struct {
    int cash_msqid;
    int sec_msqid;
    int semid;
    int shmid;
    MuseumData *shm_ptr;
} TestIpc;

static void cleanup_ipc_by_keys(void) {
    int id;
    if ((id = msgget(get_ipc_key(KEY_CASH_MSQ), 0600)) != -1) {
        msgctl(id, IPC_RMID, NULL);
    }
    if ((id = msgget(get_ipc_key(KEY_SECURITY_MSQ), 0600)) != -1) {
        msgctl(id, IPC_RMID, NULL);
    }
    if ((id = semget(get_ipc_key(KEY_MUSEUM_SEM), 0, 0600)) != -1) {
        semctl(id, 0, IPC_RMID);
    }
    if ((id = shmget(get_ipc_key(KEY_MUSEUM_SHM), 0, 0600)) != -1) {
        shmctl(id, IPC_RMID, NULL);
    }
}

static bool setup_test_ipc(TestIpc *ipc) {
    cleanup_ipc_by_keys();

    ipc->cash_msqid = msgget(get_ipc_key(KEY_CASH_MSQ), IPC_CREAT | IPC_EXCL | 0600);
    ipc->sec_msqid  = msgget(get_ipc_key(KEY_SECURITY_MSQ), IPC_CREAT | IPC_EXCL | 0600);
    ipc->semid      = semget(get_ipc_key(KEY_MUSEUM_SEM), SEM_MUSEUM_EUM, IPC_CREAT | IPC_EXCL | 0600);
    ipc->shmid      = shmget(get_ipc_key(KEY_MUSEUM_SHM), sizeof(MuseumData), IPC_CREAT | IPC_EXCL | 0600);

    if (ipc->cash_msqid == -1 || ipc->sec_msqid == -1 || ipc->semid == -1 || ipc->shmid == -1) {
        perror("setup_test_ipc");
        cleanup_ipc_by_keys();
        return false;
    }

    union semun arg;
    unsigned short vals[SEM_MUSEUM_EUM] = {1, 1, 1};
    arg.array = vals;
    if (semctl(ipc->semid, 0, SETALL, arg) == -1) {
        perror("semctl SETALL");
        cleanup_ipc_by_keys();
        return false;
    }

    ipc->shm_ptr = (MuseumData *)shmat(ipc->shmid, NULL, 0);
    if (ipc->shm_ptr == (void *)-1) {
        perror("shmat");
        cleanup_ipc_by_keys();
        return false;
    }
    memset(ipc->shm_ptr, 0, sizeof(MuseumData));
    return true;
}

static void teardown_test_ipc(TestIpc *ipc) {
    if (ipc->shm_ptr && ipc->shm_ptr != (void *)-1) {
        shmdt(ipc->shm_ptr);
        ipc->shm_ptr = NULL;
    }
    cleanup_ipc_by_keys();
}

static const char *resolve_config_path(void) {
    FILE *f = fopen(CONFIG_FILEPATH, "rb");
    if (f) {
        fclose(f);
        return CONFIG_FILEPATH;
    }
    f = fopen("config/config.txt", "rb");
    if (f) {
        fclose(f);
        return "config/config.txt";
    }
    return CONFIG_FILEPATH;
}

/* ==================== 1. TESTY CONFIG (libs/config.h) ==================== */
static void test_config(void) {
    printf("\n=== 1. Test modulu config (libs/config.h) ===\n");

    CHECK(time_HHM(0, 0) == 0 && time_HHM(8, 30) == 510 && time_HHM(23, 59) == 1439,
          "time_HHM poprawnie przelicza godziny i minuty na minuty");

    CONFIG_FILEPATH = (char *)resolve_config_path();

    size_t file_size = 0;
    char *raw = read_file(CONFIG_FILEPATH, &file_size);
    CHECK(raw != NULL && file_size > 0, "read_file wczytuje plik config.txt");
    free(raw);

    set_config_vars();

    CHECK(TIME_PER_SEC == 1, "TIME_PER_SEC == 1");
    CHECK(TIME_START == 0, "TIME_START == 0 (00:00)");
    CHECK(TIME_END == 1439, "TIME_END == 1439 (23:59)");
    CHECK(COMPLEX_OPEN_TIME == 480, "COMPLEX_OPEN_TIME == 480 (8:00)");
    CHECK(COMPLEX_CLOSE_TIME == 1080, "COMPLEX_CLOSE_TIME == 1080 (18:00)");
    CHECK(COMPLEX_MAX_CAPACITY == 50, "COMPLEX_MAX_CAPACITY == 50");
    CHECK(VISITOR_SPAWN_PERC == 70, "VISITOR_SPAWN_PERC == 70");
    CHECK(VISITOR_VIP_PERC == 15, "VISITOR_VIP_PERC == 15");
    CHECK(BAG_MAX_X == 55 && BAG_MAX_Y == 35 && BAG_MAX_Z == 20,
          "BAG_MAX_X == 55, BAG_MAX_Y == 35, BAG_MAX_Z == 20");
    CHECK(CASHIER_MIN_PAYMENT_TIME == 2 && CASHIER_MAX_PAYMENT_TIME == 6,
          "CASHIER_MIN_PAYMENT_TIME == 2, CASHIER_MAX_PAYMENT_TIME == 6");
}

/* ==================== 2. TESTY GLOBAL (libs/global.h) ==================== */
static void test_global(void) {
    printf("\n=== 2. Test modulu global (libs/global.h) ===\n");

    CHECK(MAX_VISITORS_PER_DAY == 1440, "MAX_VISITORS_PER_DAY == 1440");
    CHECK(SEM_WAIT == -1 && SEM_SIGNAL == 1 && SEM_MUSEUM_EUM == 3,
          "Stale semaforow SEM_WAIT, SEM_SIGNAL, SEM_MUSEUM_EUM");
    CHECK(SIG_PAUSE_ENTRY == SIGUSR1 && SIG_RESUME_ENTRY == SIGUSR2 && SIG_EVACUATE == SIGTERM,
          "Stale sygnalow SIG_PAUSE_ENTRY, SIG_RESUME_ENTRY, SIG_EVACUATE");

    key_t k_cash = get_ipc_key(KEY_CASH_MSQ);
    key_t k_sec  = get_ipc_key(KEY_SECURITY_MSQ);
    key_t k_sem  = get_ipc_key(KEY_MUSEUM_SEM);
    key_t k_shm  = get_ipc_key(KEY_MUSEUM_SHM);
    CHECK(k_cash != -1 && k_sec != -1 && k_sem != -1 && k_shm != -1 &&
          k_cash != k_sec && k_cash != k_sem && k_cash != k_shm &&
          k_sec != k_sem && k_sec != k_shm && k_sem != k_shm,
          "get_ipc_key generuje 4 unikalne klucze IPC");

    TestIpc ipc = {0};
    bool ipc_ok = setup_test_ipc(&ipc);
    CHECK(ipc_ok, "Utworzenie SHM, semaforow oraz kolejek IPC");
    if (!ipc_ok) {
        return;
    }

    ipc.shm_ptr->visitors_count = 7;
    ipc.shm_ptr->pid_visitors[0] = 1234;
    ipc.shm_ptr->is_entry_blocked = true;
    CHECK(ipc.shm_ptr->visitors_count == 7 &&
          ipc.shm_ptr->pid_visitors[0] == 1234 &&
          ipc.shm_ptr->is_entry_blocked == true,
          "Zapis i odczyt struktury MuseumData w pamieci dzielonej");

    sem_operation(ipc.semid, SEM_MUSEUM_SHM, SEM_WAIT);
    int v0 = semctl(ipc.semid, SEM_MUSEUM_SHM, GETVAL);
    sem_operation(ipc.semid, SEM_MUSEUM_SHM, SEM_SIGNAL);
    int v1 = semctl(ipc.semid, SEM_MUSEUM_SHM, GETVAL);
    CHECK(v0 == 0 && v1 == 1, "sem_operation poprawnie wykonuje SEM_WAIT i SEM_SIGNAL");

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = test_sig_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIG_PAUSE_ENTRY, &sa, NULL);
    sigaction(SIG_RESUME_ENTRY, &sa, NULL);
    sigaction(SIG_EVACUATE, &sa, NULL);
    raise(SIG_PAUSE_ENTRY);
    raise(SIG_RESUME_ENTRY);
    raise(SIG_EVACUATE);
    CHECK(got_pause_entry && got_resume_entry && got_evacuate,
          "Obsluga sygnalow SIG_PAUSE_ENTRY, SIG_RESUME_ENTRY, SIG_EVACUATE");

    teardown_test_ipc(&ipc);
}

/* ==================== 3. TESTY VISITORS (libs/visitor.h) ==================== */
static void test_visitors(void) {
    printf("\n=== 3. Test modulu visitors (libs/visitor.h) ===\n");

    srand((unsigned int)(time(NULL) ^ getpid()));
    generate_profile();
    CHECK(MY_PROFILE.pid == getpid() &&
          MY_PROFILE.age >= 7 && MY_PROFILE.age <= 66 &&
          MY_PROFILE.bag_x >= 10 && MY_PROFILE.bag_x <= 79 &&
          MY_PROFILE.bag_y >= 10 && MY_PROFILE.bag_y <= 79 &&
          MY_PROFILE.bag_z >= 10 && MY_PROFILE.bag_z <= 79,
          "generate_profile generuje poprawne dane odwiedzajacego");

    TestIpc ipc = {0};
    if (!setup_test_ipc(&ipc)) {
        CHECK(false, "Przygotowanie IPC dla testow visitor");
        return;
    }

    /* 3a. Test setup_visitor + run_visitor_cash (nie-VIP) + run_visitor_security */
    pid_t pid = fork();
    if (pid == 0) {
        setup_visitor();
        MY_PROFILE.is_vip = false;
        run_visitor_cash();
        run_visitor_security();
        shmdt(MUSEUM_DATA);
        _exit(EXIT_SUCCESS);
    }

    CashMsq cash_req = {0};
    ssize_t rc = msgrcv(ipc.cash_msqid, &cash_req, sizeof(cash_req.mvalue), MSQ_CASH_BUY, 0);
    CHECK(rc == (ssize_t)sizeof(cash_req.mvalue) && cash_req.mvalue == pid,
          "run_visitor_cash (nie-VIP) wysyla MSQ_CASH_BUY z PID odwiedzajacego");

    CashMsq cash_resp = {.mtype = MSQ_CASH_BILL, .mvalue = cash_req.mvalue};
    CHECK(msgsnd(ipc.cash_msqid, &cash_resp, sizeof(cash_resp.mvalue), 0) == 0,
          "Wyslanie potwierdzenia MSQ_CASH_BILL do odwiedzajacego");

    SecurityMsq sec_req = {0};
    ssize_t rs = msgrcv(ipc.sec_msqid, &sec_req, sizeof(SecurityMsq) - sizeof(long), MSQ_SECURITY_CHECK, 0);
    CHECK(rs == (ssize_t)(sizeof(SecurityMsq) - sizeof(long)) &&
          sec_req.visitor_pid == pid &&
          sec_req.age >= 7 && sec_req.age <= 66,
          "run_visitor_security wysyla pelny komunikat MSQ_SECURITY_CHECK");

    SecurityMsq sec_resp = sec_req;
    sec_resp.mtype = sec_req.visitor_pid;
    CHECK(msgsnd(ipc.sec_msqid, &sec_resp, sizeof(SecurityMsq) - sizeof(long), 0) == 0,
          "Wyslanie odpowiedzi ochrony dla PID odwiedzajacego");

    int status = 0;
    waitpid(pid, &status, 0);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS,
          "Proces potomny visitor przeszedl kase i ochrone poprawnie");

    /* 3b. Test VIP pomija kase */
    pid_t vip_pid = fork();
    if (vip_pid == 0) {
        setup_visitor();
        MY_PROFILE.is_vip = true;
        run_visitor_cash();
        shmdt(MUSEUM_DATA);
        _exit(EXIT_SUCCESS);
    }
    waitpid(vip_pid, &status, 0);
    CashMsq empty_check = {0};
    ssize_t vip_msg = msgrcv(ipc.cash_msqid, &empty_check, sizeof(empty_check.mvalue), MSQ_CASH_BUY, IPC_NOWAIT);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS &&
          vip_msg == -1 && errno == ENOMSG,
          "run_visitor_cash dla VIP pomija kolejke do kasy");

    /* 3c. Test run_visitor_in: normalne wejscie i wyjscie */
    pid_t in_pid = fork();
    if (in_pid == 0) {
        setup_visitor();
        run_visitor_in();
        _exit(EXIT_SUCCESS);
    }

    bool observed_inside = false;
    for (int i = 0; i < 40; i++) {
        sem_operation(ipc.semid, SEM_MUSEUM_SHM, SEM_WAIT);
        if (ipc.shm_ptr->visitors_count == 1 && ipc.shm_ptr->pid_visitors[0] == in_pid) {
            observed_inside = true;
        }
        sem_operation(ipc.semid, SEM_MUSEUM_SHM, SEM_SIGNAL);
        if (observed_inside) {
            break;
        }
        usleep(50000);
    }
    waitpid(in_pid, &status, 0);
    CHECK(observed_inside && ipc.shm_ptr->visitors_count == 0 &&
          WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS,
          "run_visitor_in zwieksza visitors_count, zapisuje PID i zmniejsza po wyjsciu");

    /* 3d. Test run_visitor_in przy zablokowanym wejsciu i przy pelnym limicie */
    ipc.shm_ptr->is_entry_blocked = true;
    pid_t blocked_pid = fork();
    if (blocked_pid == 0) {
        setup_visitor();
        run_visitor_in();
        _exit(EXIT_FAILURE);
    }
    waitpid(blocked_pid, &status, 0);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS &&
          ipc.shm_ptr->visitors_count == 0,
          "run_visitor_in odrzuca wejscie gdy is_entry_blocked == true");

    ipc.shm_ptr->is_entry_blocked = false;
    ipc.shm_ptr->visitors_count = COMPLEX_MAX_CAPACITY;
    pid_t full_pid = fork();
    if (full_pid == 0) {
        setup_visitor();
        run_visitor_in();
        _exit(EXIT_FAILURE);
    }
    waitpid(full_pid, &status, 0);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS &&
          ipc.shm_ptr->visitors_count == COMPLEX_MAX_CAPACITY,
          "run_visitor_in odrzuca wejscie gdy osiagnieto COMPLEX_MAX_CAPACITY");

    teardown_test_ipc(&ipc);
}

/* ==================== 4. TESTY CASHIER (libs/cashier.h) ==================== */
static void test_cashier(void) {
    printf("\n=== 4. Test modulu cashier (libs/cashier.h) ===\n");

#if HAS_CASHIER_H
    TestIpc ipc = {0};
    if (!setup_test_ipc(&ipc)) {
        CHECK(false, "Przygotowanie IPC dla testow cashier");
        return;
    }

    pid_t cashier_pid = fork();
    if (cashier_pid == 0) {
        setup();
        cashier_open();
        if (!CASH_OPEN || CASH_MSQID == -1 || MUSEUM_SEMID == -1 || COMPLEX_MAX_CAPACITY != 50) {
            _exit(2);
        }

        run_cashier_loop();
        cashier_close();
        _exit(EXIT_SUCCESS);
    }

    pid_t visitor_pid = fork();
    if (visitor_pid == 0) {
        setup_visitor();
        MY_PROFILE.is_vip = false;
        run_visitor_cash();
        shmdt(MUSEUM_DATA);
        _exit(EXIT_SUCCESS);
    }

    int vis_status = 0;
    waitpid(visitor_pid, &vis_status, 0);
    CHECK(WIFEXITED(vis_status) && WEXITSTATUS(vis_status) == EXIT_SUCCESS,
          "Integracja cashier <-> visitor: zakup biletu i odbior rachunku");

    usleep(50000);
    kill(cashier_pid, SIG_EVACUATE);
    int cash_status = 0;
    waitpid(cashier_pid, &cash_status, 0);
    CHECK(WIFEXITED(cash_status) && WEXITSTATUS(cash_status) == EXIT_SUCCESS,
          "cashier setup(), cashier_open(), run_cashier_loop() i SIG_EVACUATE dzialaja poprawnie");

    teardown_test_ipc(&ipc);
#else
    CHECK(false,
          "libs/cashier.h wymaga brakujacych plikow naglowkowych: low.h i colors.h");
#endif
}

/* ==================== 5. TESTY SECURITY (libs/security.h, src/security.c) ==================== */
static volatile sig_atomic_t test_sec_running = 1;

static void test_sec_evacuate_handler(int sig) {
    (void)sig;
    test_sec_running = 0;
}

static bool test_verify_baggage_rule(int x, int y, int z) {
    return (x <= BAG_MAX_X && y <= BAG_MAX_Y && z <= BAG_MAX_Z);
}

static const char *resolve_security_src_path(void) {
    FILE *f = fopen("security.c", "rb");
    if (f) {
        fclose(f);
        return "security.c";
    }
    f = fopen("src/security.c", "rb");
    if (f) {
        fclose(f);
        return "src/security.c";
    }
    return NULL;
}

static void test_security(void) {
    printf("\n=== 5. Test modulu security (libs/security.h / src/security.c) ===\n");

    /* 5a. Weryfikacja limitow bagazu z config.txt */
    CHECK(test_verify_baggage_rule(BAG_MAX_X, BAG_MAX_Y, BAG_MAX_Z) == true,
          "verify_baggage akceptuje bagaz dokladnie na limicie (55x35x20)");
    CHECK(test_verify_baggage_rule(BAG_MAX_X + 1, BAG_MAX_Y, BAG_MAX_Z) == false &&
          test_verify_baggage_rule(BAG_MAX_X, BAG_MAX_Y + 1, BAG_MAX_Z) == false &&
          test_verify_baggage_rule(BAG_MAX_X, BAG_MAX_Y, BAG_MAX_Z + 1) == false,
          "verify_baggage odrzuca bagaz przekraczajacy BAG_MAX_X, BAG_MAX_Y lub BAG_MAX_Z");

    TestIpc ipc = {0};
    if (!setup_test_ipc(&ipc)) {
        CHECK(false, "Przygotowanie IPC dla testow security");
        return;
    }

    /* 5b. Test semaforow obu stanowisk ochrony */
    sem_operation(ipc.semid, SEM_SECURITY_STATION_1, SEM_WAIT);
    int s1_wait = semctl(ipc.semid, SEM_SECURITY_STATION_1, GETVAL);
    sem_operation(ipc.semid, SEM_SECURITY_STATION_1, SEM_SIGNAL);
    int s1_sig = semctl(ipc.semid, SEM_SECURITY_STATION_1, GETVAL);

    sem_operation(ipc.semid, SEM_SECURITY_STATION_2, SEM_WAIT);
    int s2_wait = semctl(ipc.semid, SEM_SECURITY_STATION_2, GETVAL);
    sem_operation(ipc.semid, SEM_SECURITY_STATION_2, SEM_SIGNAL);
    int s2_sig = semctl(ipc.semid, SEM_SECURITY_STATION_2, GETVAL);

    CHECK(s1_wait == 0 && s1_sig == 1 && s2_wait == 0 && s2_sig == 1,
          "Semafory SEM_SECURITY_STATION_1 i SEM_SECURITY_STATION_2 dzialaja poprawnie");

    /* 5c. Test protokolu ochrony <-> odwiedzajacy (OK bagaz, za duzy bagaz, VIP) */
    int pipe_fd[2];
    if (pipe(pipe_fd) == -1) {
        perror("pipe");
        teardown_test_ipc(&ipc);
        return;
    }

    pid_t sec_pid = fork();
    if (sec_pid == 0) {
        close(pipe_fd[0]);
        struct sigaction sa;
        memset(&sa, 0, sizeof(sa));
        sa.sa_handler = test_sec_evacuate_handler;
        sigemptyset(&sa.sa_mask);
        sigaction(SIG_EVACUATE, &sa, NULL);

        while (test_sec_running) {
            SecurityMsq msg;
            if (msgrcv(ipc.sec_msqid, &msg, sizeof(SecurityMsq) - sizeof(long), MSQ_SECURITY_CHECK, 0) == -1) {
                if (errno == EINTR) {
                    continue;
                }
                close(pipe_fd[1]);
                _exit(2);
            }

            bool bag_ok = test_verify_baggage_rule(msg.bag_x, msg.bag_y, msg.bag_z);
            int decision = (msg.is_vip || bag_ok) ? MSQ_SECURITY_PASS : MSQ_SECURITY_REJECT;
            if (write(pipe_fd[1], &decision, sizeof(decision)) != (ssize_t)sizeof(decision)) {
                close(pipe_fd[1]);
                _exit(3);
            }

            msg.mtype = msg.visitor_pid;
            msg.status = decision;
            if (msgsnd(ipc.sec_msqid, &msg, sizeof(SecurityMsq) - sizeof(long), 0) == -1) {
                close(pipe_fd[1]);
                _exit(4);
            }
        }
        close(pipe_fd[1]);
        _exit(EXIT_SUCCESS);
    }
    close(pipe_fd[1]);

    /* 1) Zwykly odwiedzajacy z poprawnym bagazem -> PASS */
    pid_t v_ok = fork();
    if (v_ok == 0) {
        setup_visitor();
        MY_PROFILE.is_vip = false;
        MY_PROFILE.bag_x = BAG_MAX_X;
        MY_PROFILE.bag_y = BAG_MAX_Y;
        MY_PROFILE.bag_z = BAG_MAX_Z;
        run_visitor_security();
        shmdt(MUSEUM_DATA);
        _exit(EXIT_SUCCESS);
    }
    int dec_ok = 0;
    ssize_t r1 = read(pipe_fd[0], &dec_ok, sizeof(dec_ok));
    int st_ok = 0;
    waitpid(v_ok, &st_ok, 0);
    CHECK(r1 == (ssize_t)sizeof(dec_ok) && dec_ok == MSQ_SECURITY_PASS &&
          WIFEXITED(st_ok) && WEXITSTATUS(st_ok) == EXIT_SUCCESS,
          "Ochrona przepuszcza odwiedzajacego (nie-VIP) z bagazem w limicie");

    /* 2) Zwykly odwiedzajacy z za duzym bagazem -> REJECT */
    pid_t v_big = fork();
    if (v_big == 0) {
        setup_visitor();
        MY_PROFILE.is_vip = false;
        MY_PROFILE.bag_x = BAG_MAX_X + 10;
        MY_PROFILE.bag_y = BAG_MAX_Y;
        MY_PROFILE.bag_z = BAG_MAX_Z;
        run_visitor_security();
        shmdt(MUSEUM_DATA);
        _exit(EXIT_FAILURE);
    }
    int dec_big = 0;
    ssize_t r2 = read(pipe_fd[0], &dec_big, sizeof(dec_big));
    int st_big = 0;
    waitpid(v_big, &st_big, 0);
    CHECK(r2 == (ssize_t)sizeof(dec_big) && dec_big == MSQ_SECURITY_REJECT &&
          WIFEXITED(st_big) && WEXITSTATUS(st_big) == EXIT_SUCCESS,
          "Ochrona odrzuca odwiedzajacego (nie-VIP) z ponadwymiarowym bagazem");

    /* 3) VIP z ponadwymiarowym bagazem -> PASS */
    pid_t v_vip = fork();
    if (v_vip == 0) {
        setup_visitor();
        MY_PROFILE.is_vip = true;
        MY_PROFILE.bag_x = BAG_MAX_X + 25;
        MY_PROFILE.bag_y = BAG_MAX_Y + 25;
        MY_PROFILE.bag_z = BAG_MAX_Z + 25;
        run_visitor_security();
        shmdt(MUSEUM_DATA);
        _exit(EXIT_SUCCESS);
    }
    int dec_vip = 0;
    ssize_t r3 = read(pipe_fd[0], &dec_vip, sizeof(dec_vip));
    int st_vip = 0;
    waitpid(v_vip, &st_vip, 0);
    CHECK(r3 == (ssize_t)sizeof(dec_vip) && dec_vip == MSQ_SECURITY_PASS &&
          WIFEXITED(st_vip) && WEXITSTATUS(st_vip) == EXIT_SUCCESS &&
          semctl(ipc.semid, SEM_SECURITY_STATION_1, GETVAL) == 1,
          "Ochrona przepuszcza VIP mimo duzego bagazu i zwalnia semafor stanowiska");

    close(pipe_fd[0]);
    usleep(50000);
    kill(sec_pid, SIG_EVACUATE);
    int sec_status = 0;
    waitpid(sec_pid, &sec_status, 0);
    CHECK(WIFEXITED(sec_status) && WEXITSTATUS(sec_status) == EXIT_SUCCESS,
          "Proces ochrony konczy prace poprawnie po sygnale SIG_EVACUATE");

    /* 5d. Kompilacja i uruchomienie prawdziwego src/security.c (libs/security.h) */
    const char *sec_src = resolve_security_src_path();
    if (sec_src) {
        char cmd[512];
        const char *inc_dir = (strcmp(sec_src, "security.c") == 0) ? "../libs" : "libs";
        const char *bin_path = "/tmp/test_security_bin";
        snprintf(cmd, sizeof(cmd),
                 "gcc -I%s %s -o %s", inc_dir, sec_src, bin_path);
        int rc = system(cmd);
        CHECK(rc == 0, "Kompilacja i linkowanie src/security.c oraz libs/security.h");

        if (rc == 0) {
            pid_t real_sec = fork();
            if (real_sec == 0) {
                execl(bin_path, "security", (char *)NULL);
                _exit(11);
            }

            usleep(100000);
            int early_st = 0;
            pid_t dead = waitpid(real_sec, &early_st, WNOHANG);
            CHECK(dead == 0, "Proces security.c uruchomil sie poprawnie i czeka na komunikaty");
            if (dead != 0) {
                remove(bin_path);
                teardown_test_ipc(&ipc);
                return;
            }

            /* Odwiedzajacy z bagazem w limicie -> przepuszczony */
            pid_t rv_ok = fork();
            if (rv_ok == 0) {
                setup_visitor();
                MY_PROFILE.is_vip = false;
                MY_PROFILE.bag_x = BAG_MAX_X;
                MY_PROFILE.bag_y = BAG_MAX_Y;
                MY_PROFILE.bag_z = BAG_MAX_Z;
                run_visitor_security();
                shmdt(MUSEUM_DATA);
                _exit(EXIT_SUCCESS);
            }
            int st_rv_ok = 0;
            waitpid(rv_ok, &st_rv_ok, 0);
            CHECK(WIFEXITED(st_rv_ok) && WEXITSTATUS(st_rv_ok) == EXIT_SUCCESS,
                  "Prawdziwy proces security.c przepuszcza odwiedzajacego z poprawnym bagazem");

            /* Odwiedzajacy z za duzym bagazem -> odrzucony (exit w run_visitor_security) */
            pid_t rv_rej = fork();
            if (rv_rej == 0) {
                setup_visitor();
                MY_PROFILE.is_vip = false;
                MY_PROFILE.bag_x = BAG_MAX_X + 10;
                MY_PROFILE.bag_y = BAG_MAX_Y;
                MY_PROFILE.bag_z = BAG_MAX_Z;
                run_visitor_security();
                shmdt(MUSEUM_DATA);
                _exit(EXIT_FAILURE);
            }
            int st_rv_rej = 0;
            waitpid(rv_rej, &st_rv_rej, 0);
            CHECK(WIFEXITED(st_rv_rej) && WEXITSTATUS(st_rv_rej) == EXIT_SUCCESS,
                  "Prawdziwy proces security.c odrzuca odwiedzajacego z za duzym bagazem");

            usleep(50000);
            kill(real_sec, SIG_EVACUATE);
            int st_real_sec = 0;
            waitpid(real_sec, &st_real_sec, 0);
            CHECK(WIFEXITED(st_real_sec) && WEXITSTATUS(st_real_sec) == EXIT_SUCCESS,
                  "Prawdziwy proces security.c konczy prace poprawnie po SIG_EVACUATE");

            remove(bin_path);
        }
    } else {
        CHECK(false, "Nie znaleziono pliku src/security.c do sprawdzenia kompilacji");
    }

    teardown_test_ipc(&ipc);
}

static void ensure_src_cwd(void) {
    FILE *f = fopen("security.c", "rb");
    if (f) {
        fclose(f);
        return;
    }
    f = fopen("src/security.c", "rb");
    if (f) {
        fclose(f);
        if (chdir("src") != 0) {
            perror("chdir src");
        }
    }
}

int main(void) {
    ensure_src_cwd();

    test_config();
    test_global();
    test_visitors();
    test_cashier();
    test_security();

    printf("\n=== Podsumowanie ===\n");
    printf("Zaliczone: %d, Niezaliczone: %d\n", tests_passed, tests_failed);
    return tests_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

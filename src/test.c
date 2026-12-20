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

/* Stuby logowania wymagane przez libs/visitor.h i libs/cashier.h */
#ifndef LOG_STUBS_DEFINED
#define LOG_STUBS_DEFINED
enum {
    WHO__VISITOR = 1,
    WHO__VISITORS,
    WHO__CASHIER,
    ACTION__ENTERED,
    ACTION__RECIVED_BILL,
    ACTION__LEFT,
    ACTION__OPENED,
    ACTION__RECIVED_PAY,
    ACTION__CLOSED,
    LOCATION__MUSEUM,
    LOCATION__CASH_QUEUE,
    LOCATION__MUSEUM_COMPLEX,
    REASON__NONE,
    REASON__NOT_ENOUGH_SPACE,
    REASON__COMPLEX_CLOSED
};
#define log_console(who, action, location, reason) \
    { (void)(who); (void)(action); (void)(location); (void)(reason); }
#endif

#include "../libs/visitor.h"

#if (__has_include("../libs/low.h") && __has_include("../libs/colors.h")) || \
    (__has_include("low.h") && __has_include("colors.h"))
#define HAS_CASHIER_H 1
#include "../libs/cashier.h"
#else
#define HAS_CASHIER_H 0
bool CASH_OPEN = true;
#endif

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
        if (!CASH_OPEN || CASH_MSQID == -1 || COMPLEX_MAX_CAPACITY != 50) {
            _exit(2);
        }

        while (CASH_OPEN) {
            if (msgrcv(CASH_MSQID, &MSQ_CASH, sizeof(MSQ_CASH.mvalue), MSQ_CASH_BUY, IPC_NOWAIT) == -1) {
                if (errno == ENOMSG || errno == EINTR) {
                    usleep(10000);
                    continue;
                }
                _exit(3);
            }
            MSQ_CASH.mtype = MSQ_CASH_BILL;
            if (msgsnd(CASH_MSQID, &MSQ_CASH, sizeof(MSQ_CASH.mvalue), 0) == -1) {
                _exit(4);
            }
        }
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

    kill(cashier_pid, SIG_EVACUATE);
    int cash_status = 0;
    waitpid(cashier_pid, &cash_status, 0);
    CHECK(WIFEXITED(cash_status) && WEXITSTATUS(cash_status) == EXIT_SUCCESS,
          "cashier setup() i __close_complex_handler zamykaja kase po SIG_EVACUATE");

    teardown_test_ipc(&ipc);
#else
    CHECK(false,
          "libs/cashier.h wymaga brakujacych plikow naglowkowych: low.h i colors.h");
#endif
}

int main(void) {
    test_config();
    test_global();
    test_visitors();
    test_cashier();

    printf("\n=== Podsumowanie ===\n");
    printf("Zaliczone: %d, Niezaliczone: %d\n", tests_passed, tests_failed);
    return tests_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

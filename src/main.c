#include "../libs/global.h"
#include <assert.h>

#if defined(__linux__)
union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
    struct seminfo *__buf;
};
#endif

static volatile sig_atomic_t got_pause_entry = 0;
static volatile sig_atomic_t got_resume_entry = 0;
static volatile sig_atomic_t got_evacuate = 0;

static void signal_handler(int sig) {
    if (sig == SIG_PAUSE_ENTRY) {
        got_pause_entry = 1;
    } else if (sig == SIG_RESUME_ENTRY) {
        got_resume_entry = 1;
    } else if (sig == SIG_EVACUATE) {
        got_evacuate = 1;
    }
}

static int tests_passed = 0;
static int tests_failed = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (cond) {                                                            \
            printf("[PASS] %s\n", msg);                                        \
            tests_passed++;                                                    \
        } else {                                                               \
            fprintf(stderr, "[FAIL] %s (linia %d)\n", msg, __LINE__);          \
            tests_failed++;                                                    \
        }                                                                      \
    } while (0)

static void test_constants_and_enums(void) {
    printf("\n=== 1. Test stalych i enumow ===\n");
    CHECK(MAX_VISITORS_PER_DAY == 1440, "MAX_VISITORS_PER_DAY == 1440");

    CHECK(SEM_WAIT == -1 && SEM_SIGNAL == 1, "SEM_WAIT == -1 i SEM_SIGNAL == 1");
    CHECK(SEM_MUSEUM_EUM == 3, "SEM_MUSEUM_EUM (liczba semaforow) == 3");

    CHECK(SIG_PAUSE_ENTRY == SIGUSR1, "SIG_PAUSE_ENTRY == SIGUSR1");
    CHECK(SIG_RESUME_ENTRY == SIGUSR2, "SIG_RESUME_ENTRY == SIGUSR2");
    CHECK(SIG_EVACUATE == SIGTERM, "SIG_EVACUATE == SIGTERM");

    CHECK(MSQ_CASH_BUY == 1 && MSQ_CASH_BILL == 2 && MSQ_CASH_REFUND == 3,
          "Stany kolejki kasy (1, 2, 3)");
    CHECK(MSQ_SECURITY_CHECK == 1 && MSQ_SECURITY_PASS == 2 && MSQ_SECURITY_REJECT == 3,
          "Stany kolejki ochrony (1, 2, 3)");
}

static void test_ipc_keys(key_t *k_cash, key_t *k_sec, key_t *k_sem, key_t *k_shm) {
    printf("\n=== 2. Test generowania kluczy IPC (get_ipc_key) ===\n");
    *k_cash = get_ipc_key(KEY_CASH_MSQ);
    *k_sec  = get_ipc_key(KEY_SECURITY_MSQ);
    *k_sem  = get_ipc_key(KEY_MUSEUM_SEM);
    *k_shm  = get_ipc_key(KEY_MUSEUM_SHM);

    CHECK(*k_cash != -1 && *k_sec != -1 && *k_sem != -1 && *k_shm != -1,
          "Wszystkie klucze ftok sa rozne od -1");
    CHECK(*k_cash != *k_sec && *k_cash != *k_sem && *k_cash != *k_shm &&
          *k_sec != *k_sem && *k_sec != *k_shm && *k_sem != *k_shm,
          "Wszystkie wygenerowane klucze IPC sa unikalne");
}

static void test_shared_memory(key_t k_shm) {
    printf("\n=== 3. Test pamieci dzielonej (MuseumData) ===\n");
    int shmid = shmget(k_shm, sizeof(MuseumData), IPC_CREAT | IPC_EXCL | 0600);
    if (shmid == -1 && errno == EEXIST) {
        int old_id = shmget(k_shm, 0, 0600);
        if (old_id != -1) {
            shmctl(old_id, IPC_RMID, NULL);
        }
        shmid = shmget(k_shm, sizeof(MuseumData), IPC_CREAT | IPC_EXCL | 0600);
    }
    CHECK(shmid != -1, "Utworzenie segmentu pamieci dzielonej shmget");
    if (shmid == -1) {
        perror("shmget");
        return;
    }

    MuseumData *data = (MuseumData *)shmat(shmid, NULL, 0);
    CHECK(data != (void *)-1, "Dolaczenie pamieci dzielonej shmat");
    if (data != (void *)-1) {
        memset(data, 0, sizeof(MuseumData));
        data->visitors_count = 42;
        data->pid_visitors[0] = 1001;
        data->pid_visitors[MAX_VISITORS_PER_DAY - 1] = 2440;
        data->is_entry_blocked = true;

        CHECK(data->visitors_count == 42 &&
              data->pid_visitors[0] == 1001 &&
              data->pid_visitors[MAX_VISITORS_PER_DAY - 1] == 2440 &&
              data->is_entry_blocked == true,
              "Zapis i odczyt pol struktury MuseumData w SHM");

        CHECK(shmdt(data) == 0, "Odlaczenie pamieci dzielonej shmdt");
    }

    CHECK(shmctl(shmid, IPC_RMID, NULL) == 0, "Usuniecie segmentu SHM (IPC_RMID)");
}

static void test_semaphores(key_t k_sem) {
    printf("\n=== 4. Test semaforow (sem_operation) ===\n");
    int semid = semget(k_sem, SEM_MUSEUM_EUM, IPC_CREAT | IPC_EXCL | 0600);
    if (semid == -1 && errno == EEXIST) {
        int old_id = semget(k_sem, 0, 0600);
        if (old_id != -1) {
            semctl(old_id, 0, IPC_RMID);
        }
        semid = semget(k_sem, SEM_MUSEUM_EUM, IPC_CREAT | IPC_EXCL | 0600);
    }
    CHECK(semid != -1, "Utworzenie zestawu semaforow semget");
    if (semid == -1) {
        perror("semget");
        return;
    }

    union semun arg;
    unsigned short init_vals[SEM_MUSEUM_EUM] = {1, 2, 2};
    arg.array = init_vals;
    CHECK(semctl(semid, 0, SETALL, arg) == 0, "Inicjalizacja semaforow SETALL (1, 2, 2)");

    sem_operation(semid, SEM_MUSEUM_SHM, SEM_WAIT);
    int val_after_wait = semctl(semid, SEM_MUSEUM_SHM, GETVAL);
    CHECK(val_after_wait == 0, "sem_operation(SEM_WAIT) zmniejszyl SEM_MUSEUM_SHM z 1 do 0");

    sem_operation(semid, SEM_MUSEUM_SHM, SEM_SIGNAL);
    int val_after_signal = semctl(semid, SEM_MUSEUM_SHM, GETVAL);
    CHECK(val_after_signal == 1, "sem_operation(SEM_SIGNAL) zwiekszyl SEM_MUSEUM_SHM z 0 do 1");

    sem_operation(semid, SEM_SECURITY_STATION_1, SEM_WAIT);
    sem_operation(semid, SEM_SECURITY_STATION_2, SEM_WAIT);
    CHECK(semctl(semid, SEM_SECURITY_STATION_1, GETVAL) == 1 &&
          semctl(semid, SEM_SECURITY_STATION_2, GETVAL) == 1,
          "Operacje na SEM_SECURITY_STATION_1 i SEM_SECURITY_STATION_2");

    CHECK(semctl(semid, 0, IPC_RMID) == 0, "Usuniecie zestawu semaforow (IPC_RMID)");
}

static void test_cash_msq(key_t k_cash) {
    printf("\n=== 5. Test kolejki kasy (CashMsq) ===\n");
    int msqid = msgget(k_cash, IPC_CREAT | IPC_EXCL | 0600);
    if (msqid == -1 && errno == EEXIST) {
        int old_id = msgget(k_cash, 0600);
        if (old_id != -1) {
            msgctl(old_id, IPC_RMID, NULL);
        }
        msqid = msgget(k_cash, IPC_CREAT | IPC_EXCL | 0600);
    }
    CHECK(msqid != -1, "Utworzenie kolejki komunikatow kasy msgget");
    if (msqid == -1) {
        perror("msgget cash");
        return;
    }

    MSQ_CASH.mtype = MSQ_CASH_BUY;
    MSQ_CASH.mvalue = 12345;
    size_t payload_sz = sizeof(CashMsq) - sizeof(long);

    CHECK(msgsnd(msqid, &MSQ_CASH, payload_sz, 0) == 0, "Wyslanie komunikatu MSQ_CASH_BUY");

    CashMsq recv_cash = {0};
    ssize_t r = msgrcv(msqid, &recv_cash, payload_sz, MSQ_CASH_BUY, 0);
    CHECK(r == (ssize_t)payload_sz && recv_cash.mtype == MSQ_CASH_BUY && recv_cash.mvalue == 12345,
          "Odbior i weryfikacja komunikatu CashMsq");

    CHECK(msgctl(msqid, IPC_RMID, NULL) == 0, "Usuniecie kolejki kasy (IPC_RMID)");
}

static void test_security_msq(key_t k_sec) {
    printf("\n=== 6. Test kolejki ochrony (SecurityMsq) ===\n");
    int msqid = msgget(k_sec, IPC_CREAT | IPC_EXCL | 0600);
    if (msqid == -1 && errno == EEXIST) {
        int old_id = msgget(k_sec, 0600);
        if (old_id != -1) {
            msgctl(old_id, IPC_RMID, NULL);
        }
        msqid = msgget(k_sec, IPC_CREAT | IPC_EXCL | 0600);
    }
    CHECK(msqid != -1, "Utworzenie kolejki komunikatow ochrony msgget");
    if (msqid == -1) {
        perror("msgget security");
        return;
    }

    MSQ_SECURITY.mtype = MSQ_SECURITY_CHECK;
    MSQ_SECURITY.visitor_pid = getpid();
    MSQ_SECURITY.age = 27;
    MSQ_SECURITY.is_male = false;
    MSQ_SECURITY.bag_x = 30;
    MSQ_SECURITY.bag_y = 20;
    MSQ_SECURITY.bag_z = 10;
    MSQ_SECURITY.is_vip = true;

    size_t payload_sz = sizeof(SecurityMsq) - sizeof(long);
    CHECK(msgsnd(msqid, &MSQ_SECURITY, payload_sz, 0) == 0,
          "Wyslanie komunikatu MSQ_SECURITY_CHECK");

    SecurityMsq recv_sec = {0};
    ssize_t r = msgrcv(msqid, &recv_sec, payload_sz, MSQ_SECURITY_CHECK, 0);
    CHECK(r == (ssize_t)payload_sz &&
          recv_sec.mtype == MSQ_SECURITY_CHECK &&
          recv_sec.visitor_pid == getpid() &&
          recv_sec.age == 27 &&
          recv_sec.is_male == false &&
          recv_sec.bag_x == 30 &&
          recv_sec.bag_y == 20 &&
          recv_sec.bag_z == 10 &&
          recv_sec.is_vip == true,
          "Odbior i weryfikacja wszystkich pol SecurityMsq");

    CHECK(msgctl(msqid, IPC_RMID, NULL) == 0, "Usuniecie kolejki ochrony (IPC_RMID)");
}

static void test_signals(void) {
    printf("\n=== 7. Test sygnalow (SIGNALS) ===\n");
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);

    CHECK(sigaction(SIG_PAUSE_ENTRY, &sa, NULL) == 0 &&
          sigaction(SIG_RESUME_ENTRY, &sa, NULL) == 0 &&
          sigaction(SIG_EVACUATE, &sa, NULL) == 0,
          "Rejestracja obslugi SIG_PAUSE_ENTRY, SIG_RESUME_ENTRY, SIG_EVACUATE");

    raise(SIG_PAUSE_ENTRY);
    raise(SIG_RESUME_ENTRY);
    raise(SIG_EVACUATE);

    CHECK(got_pause_entry == 1 && got_resume_entry == 1 && got_evacuate == 1,
          "Dostarczenie i obsluga wszystkich trzech sygnalow");
}

int main(void) {
    key_t k_cash = -1, k_sec = -1, k_sem = -1, k_shm = -1;

    test_constants_and_enums();
    test_ipc_keys(&k_cash, &k_sec, &k_sem, &k_shm);
    test_shared_memory(k_shm);
    test_semaphores(k_sem);
    test_cash_msq(k_cash);
    test_security_msq(k_sec);
    test_signals();

    printf("\n=== Podsumowanie ===\n");
    printf("Zaliczone: %d, Niezaliczone: %d\n", tests_passed, tests_failed);
    return tests_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

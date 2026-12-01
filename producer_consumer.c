/*
 * producer_consumer.c
 * Masalah Producer-Consumer (bounded buffer) dengan semafor POSIX.
 * Sistem Operasi IN3402 - Minggu 6 (padanan slide 15, 16, 17).
 *
 * Kompilasi (urutan BENAR, sesuai slide 15-16):
 *   gcc -Wall -pthread producer_consumer.c -o pc_benar
 *
 * Kompilasi (urutan SALAH, untuk demo deadlock):
 *   gcc -Wall -pthread -DURUTAN_SALAH producer_consumer.c -o pc_salah
 */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>

#define N                5    /* jumlah slot buffer          */
#define JML_PRODUSEN     2
#define JML_KONSUMEN     2
#define ITEM_PER_THREAD  6    /* tiap produsen/konsumen: 6 item */

/* ---- buffer bersama (data bersama = bagian kritis) ---- */
int buffer[N];
int masuk  = 0;               /* indeks tempat produsen menulis */
int keluar = 0;               /* indeks tempat konsumen mengambil */

/* ---- tiga semafor (slide 15-17) ---- */
sem_t mutex;                  /* biner,   awal 1 : akses eksklusif   */
sem_t empty;                  /* pencacah, awal N : jumlah slot KOSONG */
sem_t full;                   /* pencacah, awal 0 : jumlah slot TERISI */

/* ---- bantuan untuk pengamatan ---- */
volatile int kemajuan = 0;    /* naik tiap ada item diproduksi/dikonsumsi */
long total_produksi = 0, total_konsumsi = 0;
pthread_mutex_t lock_cetak = PTHREAD_MUTEX_INITIALIZER;

void *produsen(void *arg) {
    int id = *(int *)arg;
    for (int i = 0; i < ITEM_PER_THREAD; i++) {
        int item = id * 100 + i;          /* hasilkan item */
        usleep(100000);                   /* produsen agak lambat */

#ifndef URUTAN_SALAH
        sem_wait(&empty);                 /* (1) tunggu slot kosong */
        sem_wait(&mutex);                 /* (2) baru ambil kunci   */
#else
        sem_wait(&mutex);                 /* (2) kunci DULU  <-- SALAH */
        sem_wait(&empty);                 /* (1) baru tunggu slot      */
#endif
        buffer[masuk] = item;          /* tambahkan item */
        printf("Produsen %d  menaruh  %3d  di slot %d\n", id, item, masuk);
        masuk = (masuk + 1) % N;
        total_produksi += item;
        kemajuan++;
        sem_post(&mutex);                 /* (3) lepas kunci */
        sem_post(&full);                  /* (4) ada item baru */
    }
    return NULL;
}

void *konsumen(void *arg) {
    int id = *(int *)arg;
    for (int i = 0; i < ITEM_PER_THREAD; i++) {
#ifndef URUTAN_SALAH
        sem_wait(&full);                  /* (1) tunggu ada item  */
        sem_wait(&mutex);                 /* (2) baru ambil kunci */
#else
        sem_wait(&mutex);                 /* (2) kunci DULU  <-- SALAH */
        sem_wait(&full);                  /* (1) baru tunggu item      */
#endif
        int item = buffer[keluar];     /* ambil item */
        printf("    Konsumen %d mengambil %3d dari slot %d\n", id, item, keluar);
        keluar = (keluar + 1) % N;
        total_konsumsi += item;
        kemajuan++;
        sem_post(&mutex);                 /* (3) lepas kunci */
        sem_post(&empty);                 /* (4) ada slot kosong */
        usleep(250000);                   /* konsumsi item (lebih lambat) */
    }
    return NULL;
}

int main(void) {
    pthread_t tp[JML_PRODUSEN], tk[JML_KONSUMEN];
    int idp[JML_PRODUSEN], idk[JML_KONSUMEN];

    sem_init(&mutex, 0, 1);
    sem_init(&empty, 0, N);
    sem_init(&full,  0, 0);

#ifdef URUTAN_SALAH
    printf("== MODE URUTAN SALAH: kunci diambil sebelum menunggu ketersediaan ==\n");
#else
    printf("== MODE URUTAN BENAR: tunggu ketersediaan dulu, baru kunci ==\n");
#endif
    printf("Buffer %d slot, %d produsen, %d konsumen\n\n",
           N, JML_PRODUSEN, JML_KONSUMEN);

    for (int i = 0; i < JML_KONSUMEN; i++) {
        idk[i] = i + 1;
        pthread_create(&tk[i], NULL, konsumen, &idk[i]);
    }
    for (int i = 0; i < JML_PRODUSEN; i++) {
        idp[i] = i + 1;
        pthread_create(&tp[i], NULL, produsen, &idp[i]);
    }

    /* Pengawas: jika tidak ada kemajuan selama 3 detik -> curiga deadlock */
    int total_target = (JML_PRODUSEN + JML_KONSUMEN) * ITEM_PER_THREAD;
    int terakhir = -1, diam = 0;
    while (kemajuan < total_target) {
        sleep(1);
        if (kemajuan == terakhir) diam++; else diam = 0;
        terakhir = kemajuan;
        if (diam >= 3) {
            printf("\n*** DEADLOCK: tidak ada kemajuan selama 3 detik "
                   "(kemajuan=%d dari %d) ***\n", kemajuan, total_target);
            printf("*** Semua thread saling menunggu, tanpa pesan galat. ***\n");
            return 1;
        }
    }

    for (int i = 0; i < JML_PRODUSEN; i++) pthread_join(tp[i], NULL);
    for (int i = 0; i < JML_KONSUMEN; i++) pthread_join(tk[i], NULL);

    printf("\nSelesai. Jumlah nilai diproduksi = %ld, dikonsumsi = %ld  -> %s\n",
           total_produksi, total_konsumsi,
           total_produksi == total_konsumsi ? "COCOK" : "TIDAK COCOK");

    sem_destroy(&mutex); sem_destroy(&empty); sem_destroy(&full);
    return 0;
}

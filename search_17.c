#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_STUDENTS 10000
#define NAME_LEN 50
#define MAX_KEYS 200
#define REPEAT 1000
#define MAX_M 2000

typedef struct {
    char id[20];
    char name[NAME_LEN];
    char gender[10];
    int kor;
    int eng;
    int math;
    int total;
} Student;

typedef struct {
    int max_total;
    int start;
    int end;
} Index;

static long long cmp_count = 0;
static long long index_stage_cmp = 0;
static long long block_stage_cmp = 0;
static volatile long long sink = 0;

static int key_cmp(int value, int key)
{
    cmp_count++;
    return (value > key) - (value < key);
}

static int load_csv(const char *path, Student *arr)
{
    FILE *fp;
    char line[256];
    int n = 0;

    fp = fopen(path, "r");
    if (fp == NULL) {
        return -1;
    }
    fgets(line, sizeof(line), fp);
    while (n < MAX_STUDENTS && fgets(line, sizeof(line), fp) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strlen(line) == 0) {
            continue;
        }
        if (sscanf(line, "%19[^,],%49[^,],%9[^,],%d,%d,%d",
                   arr[n].id, arr[n].name, arr[n].gender,
                   &arr[n].kor, &arr[n].eng, &arr[n].math) != 6) {
            continue;
        }
        arr[n].total = arr[n].kor + arr[n].eng + arr[n].math;
        n++;
    }
    fclose(fp);
    return n;
}

static int cmp_total_qsort(const void *x, const void *y)
{
    const Student *a = (const Student *)x;
    const Student *b = (const Student *)y;
    return (a->total > b->total) - (a->total < b->total);
}

static int expand_matches(const Student *a, int n, int first, int key, int *out, int cap)
{
    int i = first, cnt = 0;

    while (i - 1 >= 0 && key_cmp(a[i - 1].total, key) == 0) {
        i--;
    }
    for (; i < n && key_cmp(a[i].total, key) == 0; i++) {
        if (cnt < cap) {
            out[cnt] = i;
        }
        cnt++;
    }
    return cnt;
}

static int binary_search(const Student *a, int n, int key, int *out, int cap)
{
    int lo = 0, hi = n - 1, mid, c, first = -1;

    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        c = key_cmp(a[mid].total, key);
        if (c == 0) {
            first = mid;
            break;
        }
        if (c < 0) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    if (first < 0) {
        return 0;
    }
    return expand_matches(a, n, first, key, out, cap);
}

static int interpolation_search(const Student *a, int n, int key, int *out, int cap)
{
    int lo = 0, hi = n - 1, pos, c, first = -1;
    long long span;

    while (lo <= hi) {
        if (key_cmp(a[lo].total, key) > 0) {
            break;
        }
        if (key_cmp(a[hi].total, key) < 0) {
            break;
        }
        span = (long long)a[hi].total - a[lo].total;
        if (span == 0) {
            pos = lo;
        } else {
            pos = lo + (int)(((long long)key - a[lo].total) * (hi - lo) / span);
        }
        c = key_cmp(a[pos].total, key);
        if (c == 0) {
            first = pos;
            break;
        }
        if (c < 0) {
            lo = pos + 1;
        } else {
            hi = pos - 1;
        }
    }
    if (first < 0) {
        return 0;
    }
    return expand_matches(a, n, first, key, out, cap);
}

static int build_index(const Student *a, int n, int m, Index *t)
{
    int bs = (n + m - 1) / m, nb = 0, s, e;

    for (s = 0; s < n; s += bs) {
        e = (s + bs < n) ? s + bs : n;
        t[nb].start = s;
        t[nb].end = e;
        t[nb].max_total = a[e - 1].total;
        nb++;
    }
    return nb;
}

static int index_search(const Student *a, const Index *t, int nb, int key, int *out, int cap)
{
    int b, j, c, cnt = 0, first_block = -1;

    for (b = 0; b < nb; b++) {
        index_stage_cmp++;
        if (key_cmp(t[b].max_total, key) >= 0) {
            first_block = b;
            break;
        }
    }
    if (first_block < 0) {
        return 0;
    }

    for (b = first_block; b < nb; b++) {
        for (j = t[b].start; j < t[b].end; j++) {
            block_stage_cmp++;
            c = key_cmp(a[j].total, key);
            if (c > 0) {
                return cnt;
            }
            if (c == 0) {
                if (cnt < cap) {
                    out[cnt] = j;
                }
                cnt++;
            }
        }
    }
    return cnt;
}

static int exists_total(const Student *a, int n, int v)
{
    int i;
    for (i = 0; i < n; i++) {
        if (a[i].total == v) {
            return 1;
        }
    }
    return 0;
}

static double elapsed_us(clock_t t0, clock_t t1, long long reps)
{
    return (double)(t1 - t0) * 1000000.0 / CLOCKS_PER_SEC / (double)reps;
}

int main(int argc, char *argv[])
{
    static Student students[MAX_STUDENTS];
    static Student sorted[MAX_STUDENTS];
    static int out[MAX_STUDENTS];
    static int keys[MAX_KEYS];
    static int is_success[MAX_KEYS];
    static Index index_tbl[MAX_M + 1];
    const int m_list[] = {5, 10, 20, 50, 100, 200, 500, 1000, 2000};
    const int m_count = (int)(sizeof(m_list) / sizeof(m_list[0]));
    const char *path;
    int n, k, r, mi, m, nb, minT, maxT, v, ns = 0, nf = 0;
    long long bin_cmp, itp_cmp, c1, c2, bin_s = 0, bin_f = 0, itp_s = 0, itp_f = 0;
    long long idx_sum, blk_sum, total_sum;
    double bin_time, itp_time, build_us, search_us, best_time = -1.0;
    int best_m = 0;
    clock_t t0, t1;

    path = (argc > 1) ? argv[1] : "students.csv";
    n = load_csv(path, students);
    if (n <= 0) {
        printf("CSV 파일을 읽을 수 없습니다: %s\n", path);
        return 1;
    }
    printf("학생 %d명 로드 완료 (기준: 총점)\n", n);

    memcpy(sorted, students, sizeof(Student) * n);
    qsort(sorted, n, sizeof(Student), cmp_total_qsort);
    minT = sorted[0].total;
    maxT = sorted[n - 1].total;

    srand(20261201);
    for (k = 0; k < MAX_KEYS; k++) {
        if (k % 2 == 0) {
            is_success[k] = 1;
            keys[k] = sorted[rand() % n].total;
        } else {
            is_success[k] = 0;
            do {
                v = minT - 5 + rand() % (maxT - minT + 11);
            } while (exists_total(sorted, n, v));
            keys[k] = v;
        }
    }

    for (k = 0; k < MAX_KEYS; k++) {
        if (is_success[k]) ns++; else nf++;
    }

    bin_cmp = 0;
    itp_cmp = 0;
    for (k = 0; k < MAX_KEYS; k++) {
        cmp_count = 0;
        binary_search(sorted, n, keys[k], out, MAX_STUDENTS);
        c1 = cmp_count;
        cmp_count = 0;
        interpolation_search(sorted, n, keys[k], out, MAX_STUDENTS);
        c2 = cmp_count;
        bin_cmp += c1;
        itp_cmp += c2;
        if (is_success[k]) {
            bin_s += c1;
            itp_s += c2;
        } else {
            bin_f += c1;
            itp_f += c2;
        }
    }

    t0 = clock();
    for (r = 0; r < REPEAT; r++) {
        for (k = 0; k < MAX_KEYS; k++) {
            sink += binary_search(sorted, n, keys[k], out, MAX_STUDENTS);
        }
    }
    t1 = clock();
    bin_time = elapsed_us(t0, t1, (long long)REPEAT * MAX_KEYS);

    t0 = clock();
    for (r = 0; r < REPEAT; r++) {
        for (k = 0; k < MAX_KEYS; k++) {
            sink += interpolation_search(sorted, n, keys[k], out, MAX_STUDENTS);
        }
    }
    t1 = clock();
    itp_time = elapsed_us(t0, t1, (long long)REPEAT * MAX_KEYS);

    printf("\n[Experiment 1]\n");
    printf("Method           Avg.Comparisons    Avg.Time(us)\n");
    printf("------------------------------------------------\n");
    printf("Binary Search          %-18.2f %.4f\n", (double)bin_cmp / MAX_KEYS, bin_time);
    printf("Interpolation Search   %-18.2f %.4f\n", (double)itp_cmp / MAX_KEYS, itp_time);
    printf("\n성공 검색 (%d회) 평균 비교: Binary %.2f / Interpolation %.2f\n",
           ns, (double)bin_s / ns, (double)itp_s / ns);
    printf("실패 검색 (%d회) 평균 비교: Binary %.2f / Interpolation %.2f\n",
           nf, (double)bin_f / nf, (double)itp_f / nf);

    printf("\n[Experiment 2]\n");
    printf("Index Size (m)    Avg.Comparisons    Avg.Time(us)\n");
    printf("------------------------------------------------\n");
    for (mi = 0; mi < m_count; mi++) {
        m = m_list[mi];
        if (m > MAX_M) {
            continue;
        }

        t0 = clock();
        for (r = 0; r < REPEAT; r++) {
            sink += build_index(sorted, n, m, index_tbl);
        }
        t1 = clock();
        build_us = elapsed_us(t0, t1, REPEAT);

        nb = build_index(sorted, n, m, index_tbl);

        cmp_count = 0;
        index_stage_cmp = 0;
        block_stage_cmp = 0;
        for (k = 0; k < MAX_KEYS; k++) {
            index_search(sorted, index_tbl, nb, keys[k], out, MAX_STUDENTS);
        }
        total_sum = cmp_count;
        idx_sum = index_stage_cmp;
        blk_sum = block_stage_cmp;

        t0 = clock();
        for (r = 0; r < REPEAT; r++) {
            for (k = 0; k < MAX_KEYS; k++) {
                sink += index_search(sorted, index_tbl, nb, keys[k], out, MAX_STUDENTS);
            }
        }
        t1 = clock();
        search_us = elapsed_us(t0, t1, (long long)REPEAT * MAX_KEYS);

        printf("%-17d %-18.2f %.4f\n", m, (double)total_sum / MAX_KEYS, search_us);

        printf("   -> 색인표 비교 %.2f / 구간 내부 비교 %.2f / 색인표 생성 시간 %.4f us (검색 비용과 별도)\n",
               (double)idx_sum / MAX_KEYS, (double)blk_sum / MAX_KEYS, build_us);

        if (best_time < 0.0 || search_us < best_time) {
            best_time = search_us;
            best_m = m;
        }
    }

    printf("\nBest Index Size : %d (평균 검색 시간 %.4f us 기준)\n", best_m, best_time);
    printf("\n(sink=%lld)\n", (long long)sink);
    return 0;
}

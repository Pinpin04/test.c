#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_STUDENTS 10000
#define NAME_LEN 50
#define MAX_K 1000
#define K_START 10
#define K_STEP 10

typedef struct {
    char id[20];
    char name[NAME_LEN];
    char gender[10];
    int kor;
    int eng;
    int math;
    int total;
} Student;

static long long cmp_count = 0;

int name_cmp(const char *a, const char *b)
{
    cmp_count++;
    return strcmp(a, b);
}

int load_csv(const char *path, Student *arr)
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

void quick_sort(Student *a, int lo, int hi)
{
    int i, j, mid;
    Student tmp;
    const char *pivot;

    if (lo >= hi) {
        return;
    }

    mid = lo + (hi - lo) / 2;
    tmp = a[mid];
    a[mid] = a[hi];
    a[hi] = tmp;

    pivot = a[hi].name;
    i = lo;
    for (j = lo; j < hi; j++) {
        if (name_cmp(a[j].name, pivot) < 0) {
            tmp = a[i];
            a[i] = a[j];
            a[j] = tmp;
            i++;
        }
    }

    tmp = a[i];
    a[i] = a[hi];
    a[hi] = tmp;

    quick_sort(a, lo, i - 1);
    quick_sort(a, i + 1, hi);
}

int seq_search(const Student *a, int n, const char *key, int *idx, int cap)
{
    int i, cnt = 0;

    for (i = 0; i < n; i++) {
        if (name_cmp(a[i].name, key) == 0) {
            if (cnt < cap) {
                idx[cnt] = i;
            }
            cnt++;
        }
    }
    return cnt;
}

int bin_search(const Student *a, int n, const char *key, int *idx, int cap)
{
    int lo = 0, hi = n - 1, mid, first = -1, i, j, cnt = 0, c;

    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        c = name_cmp(a[mid].name, key);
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

    i = first;
    while (i - 1 >= 0 && name_cmp(a[i - 1].name, key) == 0) {
        i--;
    }

    j = i;
    while (j < n && name_cmp(a[j].name, key) == 0) {
        if (cnt < cap) {
            idx[cnt] = j;
        }
        cnt++;
        j++;
    }
    return cnt;
}

void print_results(const char *method, const Student *a, const int *idx, int cnt, long long comps)
{
    int i;
    const Student *s;

    printf("\n[%s] 검색 결과 (%d명)\n", method, cnt);
    if (cnt == 0) {
        printf("해당 이름의 학생이 없습니다.\n");
    }
    for (i = 0; i < cnt; i++) {
        s = &a[idx[i]];
        printf("Search Result\n");
        printf("Student ID: %s\n", s->id);
        printf("Name    : %s\n", s->name);
        printf("Korean  : %d\n", s->kor);
        printf("English : %d\n", s->eng);
        printf("Math    : %d\n", s->math);
        printf("Total   : %d\n", s->total);
    }
    printf("비교 횟수: %lld\n", comps);
}

int main(int argc, char *argv[])
{
    static Student students[MAX_STUDENTS];
    static Student sorted[MAX_STUDENTS];
    static int idx[MAX_STUDENTS];
    static char keys[MAX_K][NAME_LEN];
    char query[NAME_LEN];
    const char *path;
    int n, cnt, k, K, crossover_found = 0;
    long long quick_cmp, seq_total, bin_total, seq_one, bin_one;

    path = (argc > 1) ? argv[1] : "students.csv";

    n = load_csv(path, students);
    if (n <= 0) {
        printf("CSV 파일을 읽을 수 없습니다: %s\n", path);
        return 1;
    }
    printf("학생 %d명 로드 완료\n", n);

    memcpy(sorted, students, sizeof(Student) * n);
    cmp_count = 0;
    quick_sort(sorted, 0, n - 1);
    quick_cmp = cmp_count;
    printf("퀵 정렬 비교 횟수: %lld\n", quick_cmp);

    printf("\n검색할 학생 이름: ");
    if (scanf("%49s", query) != 1) {
        return 1;
    }

    cmp_count = 0;
    cnt = seq_search(students, n, query, idx, MAX_STUDENTS);
    seq_one = cmp_count;
    print_results("순차 탐색", students, idx, cnt, seq_one);

    cmp_count = 0;
    cnt = bin_search(sorted, n, query, idx, MAX_STUDENTS);
    bin_one = cmp_count;
    print_results("퀵 정렬 + 이진 탐색", sorted, idx, cnt, bin_one);

    srand(20261201);
    for (k = 0; k < MAX_K; k++) {
        if (rand() % 2 == 0) {
            strcpy(keys[k], students[rand() % n].name);
        } else {
            sprintf(keys[k], "없는이름%d", k + 1);
        }
    }

    seq_total = 0;
    bin_total = quick_cmp;

    printf("\nComparison Results\n");
    printf("K      Sequential     Quick + Binary\n");
    printf("--------------------------------------\n");

    for (k = 0; k < MAX_K; k++) {
        cmp_count = 0;
        seq_search(students, n, keys[k], idx, MAX_STUDENTS);
        seq_total += cmp_count;

        cmp_count = 0;
        bin_search(sorted, n, keys[k], idx, MAX_STUDENTS);
        bin_total += cmp_count;

        K = k + 1;
        if (K >= K_START && (K - K_START) % K_STEP == 0) {
            printf("%-6d %-14lld %-14lld", K, seq_total, bin_total);
            if (!crossover_found && bin_total < seq_total) {
                printf("  <- 역전 구간");
                crossover_found = 1;
            }
            printf("\n");
        }
    }

    return 0;
}

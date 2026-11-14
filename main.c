#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>

#define MAX_BUFFER_EVENTS 100
#define MAX_ARCHIVE_EVENTS 500
#define ARCHIVE_INTERVAL_MIN 30
#define DUPLICATE_WINDOW_MIN 10
#define LINE_BUFFER_SIZE 256

typedef struct
{
    int h;
    int m;
    int node;
    int jobs;
    int duration;
} Event;

int main(void)
{
    setlocale(LC_ALL, "");
    printf("Формирование и анализ архива событий инфраструктуры (вариант 52)\n");
    return 0;
}

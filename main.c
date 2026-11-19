#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>

#define MAX_BUFFER_EVENTS 100
#define MAX_ARCHIVE_EVENTS 500
#define ARCHIVE_INTERVAL_MIN 30
#define DUPLICATE_WINDOW_MIN 10
#define MINUTES_PER_HOUR 60
#define HOURS_PER_DAY 24
#define LINE_BUFFER_SIZE 256
#define EVENT_FIELDS_COUNT 5

typedef struct
{
    int h;
    int m;
    int node;
    int jobs;
    int duration;
} Event;

int read_line(char *buffer, int buffer_size);
int parse_event(const char *line, Event *out_event);

int main(void)
{
    setlocale(LC_ALL, "");
    char input_line[LINE_BUFFER_SIZE];
    Event item;
    if (read_line(input_line, LINE_BUFFER_SIZE) && parse_event(input_line, &item))
    {
        printf("%02d:%02d %02d %d %d\n", item.h, item.m, item.node, item.jobs, item.duration);
    }
    return 0;
}

int read_line(char *buffer, int buffer_size)
{
    if (buffer == NULL || buffer_size <= 1)
    {
        return 0;
    }

    if (fgets(buffer, buffer_size, stdin) == NULL)
    {
        buffer[0] = '\0';
        return 0;
    }

    int length = (int)strlen(buffer);
    while (length > 0 && (buffer[length - 1] == '\n' || buffer[length - 1] == '\r'))
    {
        buffer[length - 1] = '\0';
        length--;
    }

    return 1;
}

int parse_event(const char *line, Event *out_event)
{
    if (line == NULL || out_event == NULL)
    {
        return 0;
    }

    int hour_val = 0;
    int minute_val = 0;
    int node_val = 0;
    int jobs_val = 0;
    int duration_val = 0;
    char trailing_char = '\0';

    int parsed_fields = sscanf(line, "%d:%d %d %d %d %c",
        &hour_val, &minute_val, &node_val, &jobs_val, &duration_val, &trailing_char);

    if (parsed_fields != EVENT_FIELDS_COUNT)
    {
        return 0;
    }

    if (hour_val < 0 || hour_val >= HOURS_PER_DAY ||
        minute_val < 0 || minute_val >= MINUTES_PER_HOUR)
    {
        return 0;
    }

    if (node_val <= 0 || jobs_val < 0 || duration_val < 0)
    {
        return 0;
    }

    out_event->h = hour_val;
    out_event->m = minute_val;
    out_event->node = node_val;
    out_event->jobs = jobs_val;
    out_event->duration = duration_val;

    return 1;
}


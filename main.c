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
#define MINUTES_PER_DAY 1440
#define HALF_DAY_MINUTES 720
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
int add_to_buffer(Event *buffer, int *count, int max_size, Event item);
int get_period_minutes(Event start_event, Event current_event);
int get_time_distance(Event first_event, Event second_event);
int should_archive(const Event *buffer, int count, int max_size, int interval_min);
int is_duplicate(Event first_event, Event second_event, int window_min);
int filter_duplicates(const Event *source, int source_count, Event *unique_list, int *removed_count);
int compare_events(Event left_event, Event right_event);
int sort_events(Event *events, int count);

int main(void)
{
    Event buffer[MAX_BUFFER_EVENTS];
    int buffer_count = 0;
    (void)buffer;
    (void)buffer_count;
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

int add_to_buffer(Event *buffer, int *count, int max_size, Event item)
{
    if (buffer == NULL || count == NULL)
    {
        return 0;
    }

    if (*count < 0 || *count >= max_size)
    {
        return 0;
    }

    buffer[*count] = item;
    (*count)++;

    return 1;
}

int get_period_minutes(Event start_event, Event current_event)
{
    int start_total = start_event.h * MINUTES_PER_HOUR + start_event.m;
    int current_total = current_event.h * MINUTES_PER_HOUR + current_event.m;
    int elapsed = current_total - start_total;

    if (elapsed < -HALF_DAY_MINUTES)
    {
        elapsed += MINUTES_PER_DAY;
    }
    else if (elapsed < 0)
    {
        elapsed = 0;
    }

    return elapsed;
}

int get_time_distance(Event first_event, Event second_event)
{
    int first_total = first_event.h * MINUTES_PER_HOUR + first_event.m;
    int second_total = second_event.h * MINUTES_PER_HOUR + second_event.m;
    int distance = abs(first_total - second_total);

    if (distance > HALF_DAY_MINUTES)
    {
        distance = MINUTES_PER_DAY - distance;
    }

    return distance;
}

int should_archive(const Event *buffer, int count, int max_size, int interval_min)
{
    if (buffer == NULL || count <= 0)
    {
        return 0;
    }

    if (count >= max_size)
    {
        return 1;
    }

    if (count < 2)
    {
        return 0;
    }

    int elapsed_min = get_period_minutes(buffer[0], buffer[count - 1]);
    if (elapsed_min >= interval_min)
    {
        return 1;
    }

    return 0;
}

int is_duplicate(Event first_event, Event second_event, int window_min)
{
    if (first_event.node != second_event.node || first_event.jobs != second_event.jobs)
    {
        return 0;
    }

    if (get_time_distance(first_event, second_event) <= window_min)
    {
        return 1;
    }

    return 0;
}

int filter_duplicates(const Event *source, int source_count, Event *unique_list, int *removed_count)
{
    if (removed_count != NULL)
    {
        *removed_count = 0;
    }

    if (source == NULL || unique_list == NULL || removed_count == NULL || source_count <= 0)
    {
        return 0;
    }

    int unique_count = 0;
    int dropped_count = 0;

    for (int i = 0; i < source_count; i++)
    {
        int duplicate_found = 0;
        for (int j = 0; j < unique_count; j++)
        {
            if (is_duplicate(unique_list[j], source[i], DUPLICATE_WINDOW_MIN))
            {
                duplicate_found = 1;
                break;
            }
        }

        if (duplicate_found)
        {
            dropped_count++;
        }
        else
        {
            unique_list[unique_count] = source[i];
            unique_count++;
        }
    }

    *removed_count = dropped_count;
    return unique_count;
}

int compare_events(Event left_event, Event right_event)
{
    if (left_event.node != right_event.node)
    {
        return left_event.node - right_event.node;
    }

    int left_minutes = left_event.h * MINUTES_PER_HOUR + left_event.m;
    int right_minutes = right_event.h * MINUTES_PER_HOUR + right_event.m;

    return left_minutes - right_minutes;
}

int sort_events(Event *events, int count)
{
    if (events == NULL || count <= 1)
    {
        return 0;
    }

    int swap_count = 0;

    for (int i = 0; i < count - 1; i++)
    {
        for (int j = 0; j < count - 1 - i; j++)
        {
            if (compare_events(events[j], events[j + 1]) > 0)
            {
                Event temp_event = events[j];
                events[j] = events[j + 1];
                events[j + 1] = temp_event;
                swap_count++;
            }
        }
    }

    return swap_count;
}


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
#define FILE_NAME_SIZE 128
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
int find_first_by_node(const Event *events, int count, int target_node);
int write_archive_file(const char *filename, const Event *events, int count, int append_mode);
int archive_buffer(Event *buffer, int *count, const char *filename, int append_mode, int *removed_out);
int load_events_file(const char *input_name, const char *archive_name,
    Event *buffer, int *count,
    int *total_received, int *total_processed,
    int *total_removed, int *total_archived);
int read_archive_file(const char *filename, Event *events, int max_size);
int print_events_table(const Event *events, int count);

int main(void)
{
    setlocale(LC_ALL, "");

    Event buffer[MAX_BUFFER_EVENTS];
    Event archive_view[MAX_ARCHIVE_EVENTS];
    char input_line[LINE_BUFFER_SIZE];
    char input_filename[FILE_NAME_SIZE] = "input.txt";
    char archive_filename[FILE_NAME_SIZE] = "archive.txt";

    int buffer_count = 0;
    int total_received = 0;
    int total_processed = 0;
    int total_removed = 0;
    int total_archived = 0;
    int menu_choice = -1;

    printf("Формирование и анализ архива событий инфраструктуры (вариант 52)\n");
    printf("Объект: Сервис обработки изображений | Регламент: %d мин | Окно дубликатов: %d мин\n",
        ARCHIVE_INTERVAL_MIN, DUPLICATE_WINDOW_MIN);

    while (menu_choice != 0)
    {
        printf("\nГлавное меню:\n");
        printf("1 - Загрузить поток событий из файла\n");
        printf("2 - Ввести одно событие вручную\n");
        printf("3 - Показать оперативный буфер\n");
        printf("4 - Выполнить принудительную архивацию буфера\n");
        printf("5 - Найти первую запись заданного узла\n");
        printf("6 - Показать архив и сводную статистику\n");
        printf("7 - Очистить буфер, архив и статистику\n");
        printf("0 - Выход\n");
        printf("Выберите пункт меню: ");

        if (!read_line(input_line, LINE_BUFFER_SIZE))
        {
            break;
        }

        char extra_char = '\0';
        if (sscanf(input_line, "%d %c", &menu_choice, &extra_char) != 1)
        {
            printf("Ошибка: введите целое число от 0 до 7.\n");
            menu_choice = -1;
            continue;
        }

        if (menu_choice == 1)
        {
            printf("Введите имя входного файла (Enter - %s): ", input_filename);
            if (read_line(input_line, LINE_BUFFER_SIZE) && input_line[0] != '\0')
            {
                strncpy(input_filename, input_line, FILE_NAME_SIZE - 1);
                input_filename[FILE_NAME_SIZE - 1] = '\0';
            }

            int removed_before = total_removed;
            int archived_before = total_archived;
            int loaded_count = load_events_file(input_filename, archive_filename,
                buffer, &buffer_count,
                &total_received, &total_processed,
                &total_removed, &total_archived);

            if (loaded_count < 0)
            {
                printf("Ошибка: не удалось открыть входной файл '%s'.\n", input_filename);
            }
            else
            {
                printf("Прочитано корректных событий: %d\n", loaded_count);
                printf("Отброшено дубликатов за загрузку: %d\n", total_removed - removed_before);
                printf("Записано в архив за загрузку: %d\n", total_archived - archived_before);
                printf("Текущий остаток в буфере: %d\n", buffer_count);
            }
        }
        else if (menu_choice == 2)
        {
            Event new_event;
            printf("Введите событие (час:минута узел задания длительность): ");
            if (!read_line(input_line, LINE_BUFFER_SIZE) || !parse_event(input_line, &new_event))
            {
                printf("Ошибка формата: ожидается 'ЧЧ:ММ узел задания длительность' с допустимыми значениями.\n");
            }
            else if (!add_to_buffer(buffer, &buffer_count, MAX_BUFFER_EVENTS, new_event))
            {
                printf("Ошибка: оперативный буфер переполнен.\n");
            }
            else
            {
                total_received++;
                printf("Событие принято. Записей в буфере: %d\n", buffer_count);

                if (should_archive(buffer, buffer_count, MAX_BUFFER_EVENTS, ARCHIVE_INTERVAL_MIN))
                {
                    int batch_removed = 0;
                    int batch_before = buffer_count;
                    int batch_written = archive_buffer(buffer, &buffer_count,
                        archive_filename, 1, &batch_removed);

                    if (batch_written >= 0)
                    {
                        total_processed += batch_before;
                        total_removed += batch_removed;
                        total_archived += batch_written;
                        printf("Сработал регламент (%d мин). Отброшено дубликатов: %d, записано в архив: %d\n",
                            ARCHIVE_INTERVAL_MIN, batch_removed, batch_written);
                    }
                    else
                    {
                        printf("Ошибка записи в архивный файл '%s'. Данные сохранены в буфере.\n",
                            archive_filename);
                    }
                }
            }
        }
        else if (menu_choice == 3)
        {
            printf("\nОперативный буфер (%d зап.):\n", buffer_count);
            print_events_table(buffer, buffer_count);
            if (buffer_count >= 2)
            {
                int elapsed_min = get_period_minutes(buffer[0], buffer[buffer_count - 1]);
                printf("Накопленный интервал периода: %d мин из %d мин\n",
                    elapsed_min, ARCHIVE_INTERVAL_MIN);
            }
        }
        else if (menu_choice == 4)
        {
            if (buffer_count <= 0)
            {
                printf("Оперативный буфер пуст, архивировать нечего.\n");
            }
            else
            {
                int batch_removed = 0;
                int batch_before = buffer_count;
                int batch_written = archive_buffer(buffer, &buffer_count,
                    archive_filename, 1, &batch_removed);

                if (batch_written >= 0)
                {
                    total_processed += batch_before;
                    total_removed += batch_removed;
                    total_archived += batch_written;
                    printf("Принудительная архивация выполнена. Отброшено дубликатов: %d, записано в архив: %d\n",
                        batch_removed, batch_written);
                }
                else
                {
                    printf("Ошибка открытия файла архива '%s'.\n", archive_filename);
                }
            }
        }
        else if (menu_choice == 5)
        {
            int search_source = 0;
            printf("Выберите область поиска (1 - архивный файл, 2 - оперативный буфер): ");
            if (!read_line(input_line, LINE_BUFFER_SIZE) ||
                sscanf(input_line, "%d %c", &search_source, &extra_char) != 1 ||
                (search_source != 1 && search_source != 2))
            {
                printf("Ошибка: укажите 1 (архив) или 2 (буфер).\n");
                continue;
            }

            const Event *target_array = buffer;
            int target_count = buffer_count;

            if (search_source == 1)
            {
                target_count = read_archive_file(archive_filename, archive_view, MAX_ARCHIVE_EVENTS);
                target_array = archive_view;
            }

            if (target_count <= 0)
            {
                printf("Выбранный источник пуст, поиск невозможен.\n");
                continue;
            }

            int target_node = 0;
            printf("Введите номер искомого узла (целое число > 0): ");
            if (!read_line(input_line, LINE_BUFFER_SIZE) ||
                sscanf(input_line, "%d %c", &target_node, &extra_char) != 1 ||
                target_node <= 0)
            {
                printf("Ошибка: номер узла должен быть положительным целым числом.\n");
                continue;
            }

            int found_index = find_first_by_node(target_array, target_count, target_node);
            if (found_index < 0)
            {
                printf("Записи для узла %02d не найдены.\n", target_node);
            }
            else
            {
                printf("Первая запись узла %02d (позиция %d в списке):\n",
                    target_node, found_index + 1);
                print_events_table(&target_array[found_index], 1);
            }
        }
        else if (menu_choice == 6)
        {
            printf("\nСводная статистика работы:\n");
            printf("Получено корректных сообщений: %d\n", total_received);
            printf("Передано на фильтрацию:        %d\n", total_processed);
            printf("Отброшено дубликатов:          %d\n", total_removed);
            printf("Записано в архив:              %d\n", total_archived);
            printf("Сейчас в оперативном буфере:   %d\n", buffer_count);

            int archive_count = read_archive_file(archive_filename, archive_view, MAX_ARCHIVE_EVENTS);
            printf("\nСодержимое архивного файла '%s':\n", archive_filename);
            if (archive_count <= 0)
            {
                printf("Архивный файл пуст или ещё не создан.\n");
            }
            else
            {
                print_events_table(archive_view, archive_count);
            }
        }
        else if (menu_choice == 7)
        {
            buffer_count = 0;
            total_received = 0;
            total_processed = 0;
            total_removed = 0;
            total_archived = 0;
            write_archive_file(archive_filename, buffer, 0, 0);
            printf("Оперативный буфер, архивный файл и счётчики статистики очищены.\n");
        }
        else if (menu_choice == 0)
        {
            printf("Завершение работы программы.\n");
        }
        else
        {
            printf("Ошибка: пункта меню %d не существует.\n", menu_choice);
        }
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

int find_first_by_node(const Event *events, int count, int target_node)
{
    if (events == NULL || count <= 0 || target_node <= 0)
    {
        return -1;
    }

    for (int i = 0; i < count; i++)
    {
        if (events[i].node == target_node)
        {
            return i;
        }
    }

    return -1;
}

int write_archive_file(const char *filename, const Event *events, int count, int append_mode)
{
    if (filename == NULL || count < 0 || (events == NULL && count > 0))
    {
        return -1;
    }

    const char *open_mode = append_mode ? "a" : "w";
    FILE *file_ptr = fopen(filename, open_mode);
    if (file_ptr == NULL)
    {
        return -1;
    }

    for (int i = 0; i < count; i++)
    {
        fprintf(file_ptr, "%02d:%02d %02d %d %d\n",
            events[i].h, events[i].m, events[i].node,
            events[i].jobs, events[i].duration);
    }

    fclose(file_ptr);
    return count;
}

int archive_buffer(Event *buffer, int *count, const char *filename, int append_mode, int *removed_out)
{
    if (buffer == NULL || count == NULL || filename == NULL || removed_out == NULL)
    {
        return -1;
    }

    if (*count <= 0)
    {
        *removed_out = 0;
        return 0;
    }

    Event clean_events[MAX_BUFFER_EVENTS];
    int clean_count = filter_duplicates(buffer, *count, clean_events, removed_out);
    sort_events(clean_events, clean_count);

    int written_count = write_archive_file(filename, clean_events, clean_count, append_mode);
    if (written_count < 0)
    {
        return -1;
    }

    *count = 0;
    return written_count;
}

int load_events_file(const char *input_name, const char *archive_name,
    Event *buffer, int *count,
    int *total_received, int *total_processed,
    int *total_removed, int *total_archived)
{
    if (input_name == NULL || archive_name == NULL || buffer == NULL || count == NULL ||
        total_received == NULL || total_processed == NULL ||
        total_removed == NULL || total_archived == NULL)
    {
        return -1;
    }

    FILE *file_ptr = fopen(input_name, "r");
    if (file_ptr == NULL)
    {
        return -1;
    }

    char line_buf[LINE_BUFFER_SIZE];
    int accepted_lines = 0;

    while (fgets(line_buf, sizeof(line_buf), file_ptr) != NULL)
    {
        Event parsed_item;
        if (!parse_event(line_buf, &parsed_item))
        {
            continue;
        }

        if (!add_to_buffer(buffer, count, MAX_BUFFER_EVENTS, parsed_item))
        {
            break;
        }

        accepted_lines++;
        (*total_received)++;

        if (should_archive(buffer, *count, MAX_BUFFER_EVENTS, ARCHIVE_INTERVAL_MIN))
        {
            int batch_removed = 0;
            int batch_before = *count;
            int batch_written = archive_buffer(buffer, count, archive_name, 1, &batch_removed);
            if (batch_written >= 0)
            {
                *total_processed += batch_before;
                *total_removed += batch_removed;
                *total_archived += batch_written;
            }
        }
    }

    fclose(file_ptr);
    return accepted_lines;
}

int read_archive_file(const char *filename, Event *events, int max_size)
{
    if (filename == NULL || events == NULL || max_size <= 0)
    {
        return -1;
    }

    FILE *file_ptr = fopen(filename, "r");
    if (file_ptr == NULL)
    {
        return -1;
    }

    char line_buf[LINE_BUFFER_SIZE];
    int loaded_count = 0;

    while (loaded_count < max_size && fgets(line_buf, sizeof(line_buf), file_ptr) != NULL)
    {
        Event item;
        if (parse_event(line_buf, &item))
        {
            events[loaded_count] = item;
            loaded_count++;
        }
    }

    fclose(file_ptr);
    return loaded_count;
}

int print_events_table(const Event *events, int count)
{
    if (events == NULL || count <= 0)
    {
        printf("Список записей пуст.\n");
        return 0;
    }

    printf("N\tВремя\tУзел\tЗадания\tДлит.(с)\n");
    for (int i = 0; i < count; i++)
    {
        printf("%d\t%02d:%02d\t%02d\t%d\t%d\n",
            i + 1, events[i].h, events[i].m,
            events[i].node, events[i].jobs, events[i].duration);
    }

    return count;
}

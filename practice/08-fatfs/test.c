#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "logic.c"
// Имитирует вставку и извлечение карты. Меняет только признак присутствия, поэтому данные в
// массиве переживают повторное подключение.
extern void set_card(int state);
// Сохраняет весь массив как образ размером 16 МиБ для независимой проверки. Режим wbx не
// позволяет перезаписать существующий файл. Результат учитывает и запись, и закрытие.
extern int export_image(const char *path);
// Создаёт FAT в массиве памяти и добавляет пять строк с шагом 2 с модельного времени. Извлекает
// и возвращает карту, проверяет маленький буфер и сверяет прочитанное с исходными байтами.
int main(int argc, char **argv) {
    FATFS volume;
    BYTE work[4096];
    /* Форматируем только статический массив disk.c в оперативной памяти. */
    MKFS_PARM options = {.fmt = FM_FAT | FM_SFD, .n_fat = 2, .au_size = 1024};
    assert(f_mkfs("", &options, work, sizeof(work)) == FR_OK);
    assert(SD_Init(&volume) == FR_OK);
    printf("FatFs mounted, type=%u\n", volume.fs_type);
    const int temp10[] = {234, 235, 237, 239, 238};
    char expected[256] = {0}, readback[256], line[40];
    UINT len;
    for (unsigned t = 0, j = 0; t < 10000; t += 100) {
        if (t % 2000)
            continue;
        int v = temp10[j++];
        int size = snprintf(line, sizeof(line), "%u,%d.%d\r\n", t, v / 10, v % 10);
        assert(size > 0 && (unsigned)size < sizeof(line));
        assert(SD_WriteLog(line, (UINT)size) == FR_OK);
        strcat(expected, line);
    }
    assert(f_mount(NULL, "", 0) == FR_OK);
    set_card(0);
    assert(SD_Init(&volume) == FR_NOT_READY);
    puts("Removed: FR_NOT_READY");
    set_card(1);
    assert(SD_Init(&volume) == FR_OK);
    assert(SD_ReadLog(readback, 5, &len) == FR_NOT_ENOUGH_CORE);
    assert(SD_ReadLog(readback, sizeof(readback), &len) == FR_OK);
    assert(len == strlen(expected) && !strcmp(readback, expected));
    printf("UART readback %u bytes:\n%s", len, readback);
    assert(f_mount(NULL, "", 0) == FR_OK);
    if (argc == 2)
        assert(export_image(argv[1]));
    fprintf(stderr, "OK: 5 records, remount, removal, short buffer and byte equality\n");
}

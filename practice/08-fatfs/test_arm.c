#include <assert.h>
#include <string.h>
#include "logic.c"
// Имитирует вставку и извлечение карты. Меняет только признак присутствия, поэтому данные в
// массиве переживают повторное подключение.
extern void set_card(int state);
// Повторяет опыт на эмулируемом Cortex-M3 без файловых функций ПК. Проверяет тип FAT16, ошибку
// при отсутствии карты и содержимое всех 52 байтов после повторного подключения.
int main(void) {
    FATFS fs;
    BYTE scratch[4096];
    MKFS_PARM opts = {.fmt = FM_FAT | FM_SFD, .n_fat = 2, .au_size = 1024};
    assert(f_mkfs("", &opts, scratch, sizeof(scratch)) == FR_OK);
    assert(SD_Init(&fs) == FR_OK && fs.fs_type == FS_FAT16);
    const char *q[] = {"0,23.4\r\n", "2000,23.5\r\n", "4000,23.7\r\n", "6000,23.9\r\n",
                       "8000,23.8\r\n"};
    for (int i = 0; i < 5; i++)
        assert(SD_WriteLog(q[i], strlen(q[i])) == FR_OK);
    assert(f_mount(NULL, "", 0) == FR_OK);
    set_card(0);
    assert(SD_Init(&fs) == FR_NOT_READY);
    set_card(1);
    assert(SD_Init(&fs) == FR_OK);
    char b[80];
    UINT read = 0;
    assert(SD_ReadLog(b, 5, &read) == FR_NOT_ENOUGH_CORE);
    assert(SD_ReadLog(b, sizeof(b), &read) == FR_OK && read == 52);
    unsigned offset = 0;
    for (int i = 0; i < 5; i++) {
        assert(!memcmp(b + offset, q[i], strlen(q[i])));
        offset += strlen(q[i]);
    }
    assert(f_mount(NULL, "", 0) == FR_OK);
    return 0;
}

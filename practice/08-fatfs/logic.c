#include "ff.h"
/* diskio на целевой плате заменяется на драйвер SD-SPI.
 * Начальный обмен: mode 0, 8 бит, 400 кГц; рабочая частота
 * выбирается после инициализации с учётом модуля и контроллера. */
// Подключает файловую систему через FatFs. Последний аргумент 1 просит сразу проверить том,
// чтобы отсутствие носителя обнаружилось до попытки открыть файл.
FRESULT SD_Init(FATFS *volume) {
    return f_mount(volume, "", 1);
}

// Открывает log.txt для добавления, записывает len байт и сверяет фактическую длину. Сохраняет
// изменения через f_sync, закрывает файл и возвращает первую возникшую ошибку.
FRESULT SD_WriteLog(const char *data, UINT len) {
    FIL f;
    UINT n = 0;
    FRESULT r = f_open(&f, "log.txt", FA_WRITE | FA_OPEN_APPEND);
    if (r != FR_OK)
        return r;
    r = f_write(&f, data, len, &n);
    // При заполнении тома код операции может быть успешным, а записанных байтов — меньше, чем
    // запрошено.
    if (r == FR_OK && n != len)
        r = FR_DISK_ERR;
    if (r == FR_OK)
        r = f_sync(&f);
    FRESULT close_status = f_close(&f);
    return r == FR_OK ? close_status : r;
}

// Оставляет один байт под завершающий ноль. Если после чтения конец файла не достигнут, буфер
// мал и возвращается ошибка. Через length вызывающий получает число прочитанных байтов.
FRESULT SD_ReadLog(char *buf, UINT capacity, UINT *length) {
    FIL f;
    if (!capacity)
        return FR_INVALID_PARAMETER;
    FRESULT r = f_open(&f, "log.txt", FA_READ);
    if (r != FR_OK)
        return r;
    // Буфер длиной 5 вмещает лишь 4 байта текста и завершающий ноль. Для 52 байтов нужен размер
    // не меньше 53.
    r = f_read(&f, buf, capacity - 1, length);
    if (r == FR_OK) {
        buf[*length] = '\0';
        if (!f_eof(&f))
            r = FR_NOT_ENOUGH_CORE;
    }
    FRESULT close_status = f_close(&f);
    return r == FR_OK ? close_status : r;
}

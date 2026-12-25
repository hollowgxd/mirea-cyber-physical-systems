/* Тестовый блочный драйвер: только буфер процесса, без доступа к дискам. */
#include <stdio.h>
#include <string.h>
#include "ff.h"
#include "diskio.h"
enum { SECTORS = 32768, SECTOR_SIZE = 512 };
// 32768 секторов по 512 байт дают 16 МиБ. Эту память выделяет ПК, не сам К1986ВЕ92QI.
static unsigned char media[SECTORS][SECTOR_SIZE];
static int present = 1;
// Имитирует вставку и извлечение карты. Меняет только признак присутствия, поэтому данные в
// массиве переживают повторное подключение.
void set_card(int state) {
    present = state;
}

// Разрешает работу с единственным устройством номер 0, если оно вставлено. В противном случае
// сообщает FatFs, что устройство не готово.
DSTATUS disk_initialize(BYTE pdrv) {
    return pdrv || !present ? STA_NOINIT : 0;
}

// Возвращает текущее состояние носителя. Поскольку аппаратной инициализации в модели нет,
// проверка совпадает с disk_initialize.
DSTATUS disk_status(BYTE pdrv) {
    return disk_initialize(pdrv);
}

// Проверяет границы запроса в секторах. Сравнение с остатком ёмкости вместо суммы sector +
// count позволяет избежать переполнения.
static int bad_range(LBA_t sector, UINT count) {
    return count == 0 || sector >= SECTORS || count > SECTORS - sector;
}

// Копирует count секторов из массива носителя в буфер программы. Перед копированием проверяет
// наличие карты и допустимость диапазона. Размер одного сектора — 512 байт.
DRESULT disk_read(BYTE pdrv, BYTE *dst, LBA_t sector, UINT count) {
    if (disk_status(pdrv))
        return RES_NOTRDY;
    if (bad_range(sector, count))
        return RES_PARERR;
    memcpy(dst, media[sector], count * SECTOR_SIZE);
    return RES_OK;
}

// Копирует данные из буфера программы в массив носителя. Направление копирования обратное по
// отношению к disk_read. К дискам компьютера функция не обращается.
DRESULT disk_write(BYTE pdrv, const BYTE *src, LBA_t sector, UINT count) {
    if (disk_status(pdrv))
        return RES_NOTRDY;
    if (bad_range(sector, count))
        return RES_PARERR;
    memcpy(media[sector], src, count * SECTOR_SIZE);
    return RES_OK;
}

// Отвечает на служебные запросы FatFs: число секторов, их размер и размер блока. Для массива в
// памяти CTRL_SYNC завершается сразу, так как очереди отложенной записи нет.
DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *data) {
    if (disk_status(pdrv))
        return RES_NOTRDY;
    switch (cmd) {
    case CTRL_SYNC:
        return RES_OK;
    case GET_SECTOR_COUNT:
        *(LBA_t *)data = SECTORS;
        return RES_OK;
    case GET_SECTOR_SIZE:
        *(WORD *)data = SECTOR_SIZE;
        return RES_OK;
    case GET_BLOCK_SIZE:
        *(DWORD *)data = 1;
        return RES_OK;
    default:
        return RES_PARERR;
    }
}

// Сохраняет весь массив как образ размером 16 МиБ для независимой проверки. Режим wbx не
// позволяет перезаписать существующий файл. Результат учитывает и запись, и закрытие.
int export_image(const char *path) {
    FILE *f = fopen(path, "wbx");
    if (!f)
        return 0;
    size_t n = fwrite(media, SECTOR_SIZE, SECTORS, f);
    int r = fclose(f);
    return n == SECTORS && !r;
}

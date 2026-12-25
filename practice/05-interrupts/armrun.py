"""Эмуляция проверок, не модель платы. Требуются clang, ld.lld, pyelftools и unicorn."""

from pathlib import Path
import tempfile, subprocess, os, struct, sys
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB, UC_HOOK_CODE
from unicorn.arm_const import (
    UC_ARM_REG_R0 as R0,
    UC_ARM_REG_R1 as R1,
    UC_ARM_REG_SP as SP,
    UC_ARM_REG_LR as LR,
    UC_ARM_REG_PC as PC,
    UC_CPU_ARM_CORTEX_M3,
)


# Выполняет одну команду сборки и ждёт завершения. При ошибке останавливает проверку, чтобы не
# попытаться запустить неполный исполняемый файл.
def invoke(cmd):
    subprocess.run(list(map(str, cmd)), check=True)


root = Path(__file__).resolve().parent
os.chdir(root)
# В варианте с FatFs для образа нужен отдельный участок памяти, а в опыте с фильтром —
# арифметика float.
sd = Path("fatfs/ff.c").exists()
flt = Path("logic.c").read_text().find("float ") >= 0
# Заголовки, вспомогательный код и результат сборки существуют только во время проверки.
with tempfile.TemporaryDirectory() as td:
    t = Path(td)
    (t / "assert.h").write_text("""extern volatile unsigned n_checks;
extern void fault(unsigned line);
#define assert(x) do { ++n_checks; if(!(x))fault(__LINE__); } while(0)
""")
    (t / "stdio.h").write_text("""#include <stddef.h>
#define printf(...) ((void)0)
#define puts(...) ((void)0)
#define fprintf(...) ((void)0)
""")
    (t / "math.h").write_text("#define fabs(x) ((x)<0?-(x):(x))\n")
    (t / "string.h").write_text("""#include <stddef.h>
void *memcpy(void*,const void*,size_t);
void *memset(void*,int,size_t);
int memcmp(const void*,const void*,size_t);
char *strchr(const char*,int);
size_t strlen(const char*);
""")
    (t / "support.c").write_text("""#include <string.h>
volatile unsigned n_checks;
// Сюда попадаем при ложном assert. Эмулятор перехватывает вызов и печатает номер строки line.
void fault(unsigned line){(void)line;for(;;)__asm__ volatile ("nop");}
// Копирует n байтов из s в d. Для пересекающихся участков такой порядок копирования не
// рассчитан.
void *memcpy(void*d,const void*s,size_t n){
  for(size_t i=0;i<n;i++)((unsigned char*)d)[i]=((const unsigned char*)s)[i];
  return d;
}
// Заполняет n байтов значением v и возвращает начальный адрес участка.
void *memset(void*d,int v,size_t n){
  for(size_t i=0;i<n;i++)((unsigned char*)d)[i]=v;
  return d;
}
// Сравнивает два участка памяти до первого разного байта. Ноль означает совпадение всех n
// байтов.
int memcmp(const void*a,const void*b,size_t n){
  for(size_t i=0;i<n;i++){
    int c=((const unsigned char*)a)[i]-((const unsigned char*)b)[i];
    if(c)return c;
  }
  return 0;
}
// Ищет первое вхождение символа v в строке. Возвращает указатель на него или нулевой указатель.
char *strchr(const char*s,int v){
  do {if(*s==v)return (char*)s;}while(*s++);return 0;
}
// Считает байты до завершающего нуля, не включая сам ноль.
size_t strlen(const char*s){size_t n=0;while(s[n])n++;return n;}
// Обнуляет n байтов для вызовов с выравниванием по четыре байта. Число 4 не задаёт длину.
void __aeabi_memclr4(void*d,size_t n){memset(d,0,n);}
// Обнуляет участок памяти при обычном вызове из сгенерированного ARM-кода.
void __aeabi_memclr(void*d,size_t n){memset(d,0,n);}
// Передаёт копирование выровненных данных в memcpy. Размер n по-прежнему задан в байтах.
void __aeabi_memcpy4(void*d,const void*s,size_t n){memcpy(d,s,n);}
// Перенаправляет служебный вызов ARM на локальную реализацию побайтового копирования.
void __aeabi_memcpy(void*d,const void*s,size_t n){memcpy(d,s,n);}
""")
    # Вариант без библиотеки компилятора: операции binary32 обслуживает Python.
    fp = [
        "f2iz",
        "ui2f",
        "i2f",
        "fadd",
        "fsub",
        "frsub",
        "fmul",
        "fdiv",
        "fcmplt",
        "fcmpgt",
        "fcmple",
        "fcmpge",
        "fcmpeq",
    ]
    if flt:
        with (t / "support.c").open("a") as h:
            for n in fp:
                h.write("// Точка входа для операции с float. Вычисление выполняет обработчик soft.\nvoid __aeabi_" + n + "(void){}\n")
    # Обычный вход — main из test.c. Для FAT вместо него используется тест без стандартного
    # ввода-вывода.
    sources = ["test.c", t / "support.c"]
    if sd:
        disk = Path("disk.c").read_text().split("int export_image")[0]
        (t / "disk.c").write_text(
            disk.replace(
                "static unsigned char media",
                '__attribute__((section(".medium"))) static unsigned char media',
            )
        )
        sources = ["test_arm.c", t / "support.c", t / "disk.c", "fatfs/ff.c"]
    # Сценарий компоновщика размещает код, рабочие данные и при необходимости виртуальную карту
    # в разных областях.
    (t / "mem.ld").write_text("""ENTRY(main)
SECTIONS {
 . = 0x08000000;
 .text : { *(.text*) *(.rodata*) }
 .ARM.exidx : { *(.ARM.exidx*) }
 . = 0x20000000;
 .data : { *(.data*) }
 .bss (NOLOAD) : { *(.bss*) *(COMMON) }
 . = 0x60000000;
 .medium (NOLOAD) : { *(.medium*) }
}""")
    objects = []
    for j, s in enumerate(sources):
        of = t / f"{j}.o"
        objects.append(of)
        invoke(
            [
                os.getenv("CLANG", "clang"),
                "--target=arm-none-eabi",
                "-mthumb",
                "-mcpu=cortex-m3",
                "-std=c11",
                "-fhosted",
                "-fno-builtin",
                "-Os",
                "-Ifatfs",
                "-I" + td,
                "-c",
                s,
                "-o",
                of,
            ]
        )
    invoke([os.getenv("LLD", "ld.lld"), "-o", t / "test.elf", "-T", t / "mem.ld", *objects])
    # Создаём модель ядра. Она исполняет инструкции Thumb, но сама по себе не имитирует
    # подключённые датчики.
    u = Uc(UC_ARCH_ARM, UC_MODE_MCLASS | UC_MODE_THUMB)
    u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M3)
    u.mem_map(0x08000000, 128 * 1024)
    u.mem_map(0x20000000, 32768)
    if sd:
        u.mem_map(0x60000000, 16 * 1024 * 1024)
    with (t / "test.elf").open("rb") as f:
        elf = ELFFile(f)
        syms = {o.name: o["st_value"] for o in elf.get_section_by_name(".symtab").iter_symbols()}
        for s in elf.iter_sections():
            if s["sh_flags"] & 2 and s["sh_type"] != "SHT_NOBITS" and s["sh_size"]:
                u.mem_write(s["sh_addr"], s.data())

    # Берёт 32 бита регистра как есть и читает их как число float. Это смена представления, а не
    # превращение целого 1065353216 в большое дробное число: эти биты кодируют 1,0.
    def asfloat(x):
        return struct.unpack("<f", struct.pack("<I", x))[0]

    # Упаковывает результат операции в формат float из 32 бит и возвращает целое с тем же
    # битовым узором для записи в регистр R0.
    def asint(x):
        return struct.unpack("<I", struct.pack("<f", x))[0]

    # Заменяет вспомогательную операцию с плавающей точкой. Берёт аргументы из R0 и R1,
    # выполняет выбранное действие в Python и возвращает его результат через R0. Аппаратный блок
    # FPU здесь не используется.
    def soft(machine, pc, size, op):
        x, y = u.reg_read(R0), u.reg_read(R1)
        if op == "ui2f":
            v = asint(x)
        elif op == "f2iz":
            v = int(asfloat(x)) & 0xFFFFFFFF
        elif op == "i2f":
            v = asint(x if x < 2147483648 else x - 4294967296)
        else:
            a, b = asfloat(x), asfloat(y)
            if op.startswith("fcmp"):
                v = int(
                    {"lt": a < b, "gt": a > b, "ge": a >= b, "le": a <= b, "eq": a == b}[op[4:]]
                )
            elif op == "fdiv":
                v = asint(a / b)
            else:
                v = asint({"fadd": a + b, "fsub": a - b, "frsub": b - a, "fmul": a * b}[op])
        machine.reg_write(R0, v)

    if flt:
        for n in fp:
            addr = syms["__aeabi_" + n] & ~1
            u.hook_add(UC_HOOK_CODE, soft, user_data=n, begin=addr, end=addr)

    # Вызывается при входе в fault после проваленного assert. Считывает номер строки из R0 и
    # останавливает эмулятор, чтобы не застрять в бесконечном цикле.
    def failed(machine, pc, size, data):
        print("FAIL line:", machine.reg_read(R0))
        machine.emu_stop()

    # Младший бит адреса функции задаёт Thumb. Чтобы задать точный адрес перехвата, этот бит
    # очищают.
    fa = syms["fault"] & ~1
    u.hook_add(UC_HOOK_CODE, failed, begin=fa, end=fa)
    end = 0x0801FFF0
    u.reg_write(SP, 0x20008000)
    u.reg_write(LR, end | 1)
    # Переходим в тестовую main. Ограничения времени и числа команд страхуют от зависания.
    u.emu_start(syms["main"] | 1, end, timeout=12_000_000, count=70_000_000)
    n = int.from_bytes(u.mem_read(syms["n_checks"], 4), "little")
    if u.reg_read(PC) != end or u.reg_read(R0) != 0 or not n:
        raise RuntimeError(("No normal return", hex(u.reg_read(PC)), hex(u.reg_read(R0)), n))
    print("Cortex-M3 / Thumb / Unicorn: PASS, assertions =", n)
    print(
        "Model only; no physical I/O."
        + (" Soft float: Python binary32 hooks." if flt else "")
        + (" FAT16 medium: mapped RAM, 16 MiB." if sd else "")
    )

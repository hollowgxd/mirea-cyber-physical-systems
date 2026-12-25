"""Гостевой ARM-код обращается к виртуальной памяти регистров, не к устройству."""

from pathlib import Path
import tempfile, subprocess, os, struct
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS
from unicorn.arm_const import (
    UC_CPU_ARM_CORTEX_M3,
    UC_ARM_REG_R0 as R0,
    UC_ARM_REG_SP as SP,
    UC_ARM_REG_LR as LR,
    UC_ARM_REG_PC as PC,
)

root = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as work:
    f = Path(work)
    (f / "mem.ld").write_text("""ENTRY(init_virtual)
    SECTIONS { . = 0x08000000; .text : { *(.text*) *(.rodata*) }
     .ARM.exidx : { *(.ARM.exidx*) } . = 0x20000000;
     .data : { *(.data*) } .bss (NOLOAD) : { *(.bss*) *(COMMON) } }""")
    subprocess.run(
        [
            os.environ.get("CLANG", "clang"),
            "--target=arm-none-eabi",
            "-mthumb",
            "-mcpu=cortex-m3",
            "-std=c11",
            "-ffreestanding",
            "-fno-builtin",
            "-ffunction-sections",
            "-O2",
            "-c",
            root / "probe.c",
            "-o",
            f / "p.o",
        ],
        check=True,
    )
    subprocess.run(
        [os.environ.get("LLD", "ld.lld"), "-T", f / "mem.ld", "-o", f / "p.elf", f / "p.o"],
        check=True,
    )
    u = Uc(UC_ARCH_ARM, UC_MODE_MCLASS | UC_MODE_THUMB)
    u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M3)
    for start, size in [
        (0x08000000, 128 * 1024),
        (0x20000000, 32 * 1024),
        (0x40000000, 0x22000),
        (0xE000E000, 4096),
    ]:
        u.mem_map(start, size)
    with (f / "p.elf").open("rb") as binary:
        elf = ELFFile(binary)
        syms = {o.name: o["st_value"] for o in elf.get_section_by_name(".symtab").iter_symbols()}
        for s in elf.iter_sections():
            if s["sh_flags"] & 2 and s["sh_type"] != "SHT_NOBITS":
                u.mem_write(s["sh_addr"], s.data())

    # Записывает беззнаковое 32-битное значение по адресу a в виртуальной памяти. Младший байт
    # идёт первым, как в используемой модели ARM.
    def wr(a, x):
        u.mem_write(a, struct.pack("<I", x))

    # Читает четыре байта с виртуального адреса и возвращает их как число. Этой функцией тест
    # проверяет, какое значение код записал в регистр.
    def rd(a):
        return struct.unpack("<I", u.mem_read(a, 4))[0]

    # Находит скомпилированную функцию по имени и запускает её в эмуляторе. Аргумент и результат
    # передаются через R0, а адрес возврата позволяет проверить штатный выход.
    def call(name, a=0):
        end = 0x0801FFF0
        u.reg_write(SP, 0x20008000)
        u.reg_write(LR, end | 1)
        u.reg_write(R0, a)
        u.emu_start(syms[name] | 1, end, count=20000)
        assert u.reg_read(PC) == end
        return u.reg_read(R0)

    # HSIRDY изначально отсутствует, затем его задаёт модель стенда.
    assert call("init_virtual") == 0
    wr(0x40021000, 3)
    wr(0x40011008, 8192)
    hz = call("init_virtual")
    assert hz == 8000000
    print("HSI ready: 0 -> 1; R0 =", hz, "Hz")
    for num, t, expected in [
        (1, 0x40012C00, 50),
        (2, 0x40000000, 2),
        (3, 0x40000400, 1000),
        (4, 0x40000800, 1000),
    ]:
        psc, arr = rd(t + 40), rd(t + 44)
        assert hz == (psc + 1) * (arr + 1) * expected
        print("TIM%d: PSC=%d ARR=%d -> %d Hz" % (num, psc, arr, expected))
    assert rd(0x40004408) == 69 and rd(0x4000541C) == 40
    print("BRR=0x%02X; I2C CCR=%d" % (rd(0x40004408), rd(0x4000541C)))
    assert rd(0xE000E100) == 0x50000000
    call("TIM4_IRQHandler")
    assert call("state") == 0
    # События таймера создаёт тест вручную. Мы проверяем содержимое регистров, а не точность
    # реальных часов.
    for t in range(1, 1001):
        wr(0x40000810, 1)
        call("TIM4_IRQHandler")
        if t % 500 == 0:
            wr(0x40000010, 1)
            call("TIM2_IRQHandler")
            bsrr = rd(0x40010C10)
            assert bsrr == (1 if t == 500 else 65536)
            print("t=%d ms  GPIOB_BSRR=0x%08X" % (t, bsrr))
        assert rd(0x40000434) == t and rd(0x4001140C) == 4
    assert call("state") == 21000
    wr(0x40012400, 2)
    wr(0x4001244C, 2048)
    assert call("sample_update") == 1650 and rd(0x40012C34) == 1500
    lcd = "".join(chr(call("lcd_char", i)) for i in range(32))
    assert lcd.startswith("U=1.650 V") and lcd[16:].startswith("ADC=2048  050%")
    print(lcd[:16], "|", lcd[16:])
    print("PASS: register values and explicit IRQ calls (1000 + 2). No hardware I/O.")

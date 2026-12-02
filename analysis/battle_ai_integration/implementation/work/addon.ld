ENTRY(addon_dispatch)
native_overlay_mode = 0x0204320D;
SECTIONS {
  .text 0x02182620 : {
    KEEP(*(.text.dispatch))
    KEEP(*(.text.r10_score_command))
    KEEP(*(.text.sleep_basic_ability))
    KEEP(*(.text.encore_speed_command))
    KEEP(*(.text.substitute_attack_can_faint))
    *(.text*)
  }
  .rodata : ALIGN(4) { *(.rodata*) }
  .data : ALIGN(4) { *(.data*) }
  .bss : ALIGN(4) { *(.bss*) *(COMMON) }
  __addon_end = ALIGN(4);
  .guard 0x02199FC4 : { KEEP(*(.guard)) }
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) }
}
ASSERT(SIZEOF(.guard) == 60, "Guard must fit the existing 60-byte alignment gap");
ASSERT(__addon_end < 0x02192A00, "Overlay 170 would reach a new overlapping overlay");

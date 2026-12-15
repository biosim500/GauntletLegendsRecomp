/* Linker script for Gauntlet Legends: Recompiled mods. Game symbols stay undefined and are
   resolved by RecompModTool from syms/gauntlet.syms.toml. Hook, import and callback sections
   (.recomp_hook.<function>, .recomp_import.<mod>, ...) are left out on purpose: the linker keeps them
   as separate sections, and RecompModTool reads the target from each section name. */
SECTIONS {
    .ctors : { *(.ctors*) *(.init_array*) }
    .dtors : { *(.dtors*) }
    .text : { *(.text*) }
    .recomp_patch : { *(.recomp_patch*) }
    .recomp_force_patch : { *(.recomp_force_patch*) }
    .recomp_export : { *(.recomp_export*) }
    .recomp_event : { *(.recomp_event*) }
    .sbss : { *(.sbss*) *(.scommon*) }
    .bss : { *(.bss*) *(COMMON) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .sdata : { *(.sdata*) }
    /DISCARD/ : { *(.MIPS.*) *(.comment) *(.mdebug.*) *(.pdr) *(.reginfo) *(.eh_frame) *(.gnu.attributes) }
}

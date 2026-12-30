INCLUDE stm32h733vgtx/stm32h733vgtx_memory.ld

/* Entry Point */
ENTRY(Reset_Handler)

/* Highest address of the user mode stack */
_estack = ORIGIN(ram) + LENGTH(ram);    /* end of RAM */
/* Generate a link error if heap and stack don't fit into RAM */
_Min_Heap_Size = 0x0;      /* required amount of heap  */
_Min_Stack_Size = 0x400; /* required amount of stack */

/* Define output sections */
SECTIONS
{
  /* The startup code goes first into app_code */
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector)) /* Startup code */
    . = ALIGN(4);
  } >app_code

  /* Code that runs from ITCM. It must be copied from app_code before use, see copyTcm() in the lib_tcm_h7. */
  .itcm : ALIGN(8)
  {
    . += 8;
    itcm_start = .;
    /* Vehicle Control Loop */
    *hexray_VC_app*/app/controls/*(.text .text*)
    
    /* STM32 peripheral IRQ wrappers and dispatchers */
    *(.text.*_IRQHandler)
    *(.text.HAL_*Callback*)
    
    /* FreeRTOS and FromISR functions */
    *(.text.*FromISR*)
    
    /* Cortex-M RTOS core tick and context-switch path */
    *(.text.SysTick_Handler .text.PendSV_Handler .text.SVC_Handler)
    *(.text.xTaskIncrementTick .text.vTaskSwitchContext)

    /* User placed functions into ITCM */
    *(.itcm .itcm*)
    . = ALIGN(8);
    itcm_end = .;
  } >ITCMRAM AT> app_code
  itcm_load_start = LOADADDR(.itcm) + (itcm_start - ADDR(.itcm));

  /* The program code and other data goes into app_code */
  .text :
  {
    . = ALIGN(4);
    *(.text)           /* .text sections (code) */
    *(.text*)          /* .text* sections (code) */
    *(.glue_7)         /* glue arm to thumb code */
    *(.glue_7t)        /* glue thumb to arm code */
    *(.eh_frame)

    KEEP (*(.init))
    KEEP (*(.fini))

    . = ALIGN(4);
    _etext = .;        /* define a global symbols at end of code */
  } >app_code

  /* DEDICATED SPOT FOR RTT */
  .rtt (NOLOAD) :
  {
    KEEP(*(.rtt))
  } >DTCMRAM

  /* Data and constants that live in DTCM. Copied from app_code before main(), see copyTcm() in lib_tcm_h7. */
  .dtcm : ALIGN(8)
  {
    dtcm_start = .;
    /* Vehicle Control Loop */
    *hexray_VC_app*/app/controls/*(.rodata .rodata*)
    
    /* Standard library math functions */
    *libm.a:*(.rodata .rodata*)

    /* FreeRTOS kernel data */
    *FreeRTOS/Source/*(.rodata .rodata* .data .data*)

    /* User placed data into DTCM */
    *(.dtcm .dtcm*)
    . = ALIGN(8);
    dtcm_end = .;
  } >DTCMRAM AT> app_code
  dtcm_load_start = LOADADDR(.dtcm);

  /* Zero-initialized data that lives in DTCM. Zeroed before main(), see copyTcm() in lib_tcm_h7. */
  .dtcm_bss (NOLOAD) : ALIGN(8)
  {
    dtcm_bss_start = .;
    /* FreeRTOS kernel uninitialized data */
    *FreeRTOS/Source/*(.bss .bss* COMMON)

    /* User placed uninitialized data into DTCM */
    *(.bss.dtcm .bss.dtcm*)
    . = ALIGN(8);
    dtcm_bss_end = .;
  } >DTCMRAM

  /* Constant data goes into app_code */
  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)         /* .rodata sections (constants, strings, etc.) */
    *(.rodata*)        /* .rodata* sections (constants, strings, etc.) */
    . = ALIGN(4);
  } >app_code

  .ARM.extab   : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >app_code
  .ARM : {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } >app_code

  .preinit_array     :
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  } >app_code

  .init_array :
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
  } >app_code

  .fini_array :
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
  } >app_code

  /* used by the startup to initialize data */
  _sidata = LOADADDR(.data);

  /* Initialized data sections goes into RAM, load LMA copy after code */
  .data :
  {
    . = ALIGN(4);
    _sdata = .;        /* create a global symbol at data start */
    *(.data)           /* .data sections */
    *(.data*)          /* .data* sections */
    *(.RamFunc)        /* .RamFunc sections */
    *(.RamFunc*)       /* .RamFunc* sections */

    . = ALIGN(4);
    _edata = .;        /* define a global symbol at data end */
  } >ram AT> app_code

  /* Uninitialized data section */
  . = ALIGN(4);
  .bss :
  {
    /* This is used by the startup in order to initialize the .bss section */
    _sbss = .;         /* define a global symbol at bss start */
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)

    . = ALIGN(4);
    _ebss = .;         /* define a global symbol at bss end */
    __bss_end__ = _ebss;
  } >ram

  /* User_heap_stack section, used to check that there is enough RAM left */
  ._user_heap_stack :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >ram

  /* Remove information from the standard libraries */
  /DISCARD/ :
  {
    libc.a ( * )
    libm.a ( * )
    libgcc.a ( * )
  }

  .ARM.attributes 0 : { *(.ARM.attributes) }
}

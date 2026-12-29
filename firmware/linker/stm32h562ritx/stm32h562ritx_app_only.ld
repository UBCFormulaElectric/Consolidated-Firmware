INCLUDE stm32h562ritx/stm32h562ritx_memory.ld
MEMORY
{
  flash (rx) : ORIGIN = 0x08000000, LENGTH = 2048K /* flash overlaps boot_code, app_metadata and app_code */
}
REGION_ALIAS("code", flash);
INCLUDE stm32h562ritx/stm32h562ritx_sections.ld

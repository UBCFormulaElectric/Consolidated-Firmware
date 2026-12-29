INCLUDE stm32h733vgtx/stm32h733vgtx_memory.ld
MEMORY
{
  flash (rx) : ORIGIN = 0x08000000, LENGTH = 1024K /* flash overlaps boot_code, app_metadata and app_code */
}
REGION_ALIAS("code", flash);
INCLUDE stm32h733vgtx/stm32h733vgtx_sections.ld

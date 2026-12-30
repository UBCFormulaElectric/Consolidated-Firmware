MEMORY
{
  itcm             (rx) : ORIGIN = 0x00000400, LENGTH = 64K - 0x400 /* 0x0-0x3FF is the MPU NULL guard */
  dtcm             (rw) : ORIGIN = 0x20000000, LENGTH = 128K
  dma_ram          (rw) : ORIGIN = 0x24000000, LENGTH = 4K - 0x10 /* MPU non-cacheable region */
  boot_request_ram (rw) : ORIGIN = 0x24000FF0, LENGTH = 0x10 /* MPU non-cacheable region */
  axi_sram         (rw) : ORIGIN = 0x24001000, LENGTH = 0x4F000
  boot_code        (rx) : ORIGIN = 0x08000000, LENGTH = 128K
  app_metadata     (rx) : ORIGIN = 0x08020000, LENGTH = 1K
  app_code         (rx) : ORIGIN = 0x08020400, LENGTH = 895K
}

__boot_code_start__    = ORIGIN(boot_code);
__boot_code_size__     = LENGTH(boot_code);
__app_metadata_start__ = ORIGIN(app_metadata);
__app_metadata_size__  = LENGTH(app_metadata);
__app_code_start__     = ORIGIN(app_code);
__app_code_size__      = LENGTH(app_code);

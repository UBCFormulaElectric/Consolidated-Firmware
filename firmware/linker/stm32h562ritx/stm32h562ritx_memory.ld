MEMORY
{
  rtt_ram          (rw) : ORIGIN = 0x20000000, LENGTH = 8K          /* Start of SRAM1 */
  ram              (rw) : ORIGIN = 0x20002000, LENGTH = 0x9DFE0     /* Rest of SRAM1, SRAM2 and SRAM3 */
  boot_request_ram (rw) : ORIGIN = 0x2009FFF0, LENGTH = 0x10
  boot_code        (rx) : ORIGIN = 0x08000000, LENGTH = 128K
  app_metadata     (rx) : ORIGIN = 0x08020000, LENGTH = 1K
  app_code         (rx) : ORIGIN = 0x08020400, LENGTH = 1919K
}

__boot_code_start__    = ORIGIN(boot_code);
__boot_code_size__     = LENGTH(boot_code);
__app_metadata_start__ = ORIGIN(app_metadata);
__app_metadata_size__  = LENGTH(app_metadata);
__app_code_start__     = ORIGIN(app_code);
__app_code_size__      = LENGTH(app_code);

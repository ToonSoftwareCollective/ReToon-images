################################################################################
# Optional BCM43430/1 firmware; preserve the Toon's own board data
################################################################################
TOON_WIFI_FIRMWARE_VERSION = 4334275b5801bcf5256c3101395e7bc983ce640d
TOON_WIFI_FIRMWARE_SITE = $(call github,Infineon,ifx-linux-firmware,$(TOON_WIFI_FIRMWARE_VERSION))
TOON_WIFI_FIRMWARE_LICENSE = Proprietary (Cypress wireless connectivity devices EULA)
TOON_WIFI_FIRMWARE_LICENSE_FILES = LICENCE
TOON_WIFI_FIRMWARE_REDISTRIBUTE = YES

define TOON_WIFI_FIRMWARE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/firmware/cyfmac43430-sdio.bin \
		$(TARGET_DIR)/lib/firmware/retoon-wifi/infineon125/brcmfmac43430-sdio.bin
	$(INSTALL) -D -m 0644 $(@D)/firmware/cyfmac43430-sdio.clm_blob \
		$(TARGET_DIR)/lib/firmware/retoon-wifi/infineon125/brcmfmac43430-sdio.clm_blob
	$(INSTALL) -m 0644 $(@D)/LICENCE $(TARGET_DIR)/lib/firmware/retoon-wifi/infineon125/LICENCE
	$(INSTALL) -m 0644 $(TOON_WIFI_FIRMWARE_PKGDIR)/SHA256SUMS \
		$(TARGET_DIR)/lib/firmware/retoon-wifi/infineon125/SHA256SUMS
	$(INSTALL) -D -m 0755 $(TOON_WIFI_FIRMWARE_PKGDIR)/toon-wifi-firmware \
		$(TARGET_DIR)/usr/bin/toon-wifi-firmware
endef

$(eval $(generic-package))

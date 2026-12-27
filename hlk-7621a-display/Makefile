include $(TOPDIR)/rules.mk

PKG_NAME:=hlk-7621a-display
PKG_VERSION:=0.1.0
PKG_RELEASE:=1
PKG_LICENSE:=MIT

include $(INCLUDE_DIR)/package.mk

define Package/hlk-7621a-display
  SECTION:=utils
  CATEGORY:=Utilities
  TITLE:=HLK-7621A ST7789V display
  DEPENDS:=@TARGET_ramips_mt7621
endef

define Package/hlk-7621a-display/description
  Display RGB565 test patterns on the HLK-7621A EVB JP3 header using GPIO v2.
  Requires the SDHCI pins to be configured as GPIO in the board device tree.
endef

define Package/hlk-7621a-display/conffiles
/etc/config/hlk_display
endef

# Do not copy a binary left over from a standalone build.
define Build/Prepare
	$(INSTALL_DIR) $(PKG_BUILD_DIR)
	$(CP) ./src/Makefile ./src/lv_conf.h \
		./src/UserApp ./src/UserBsp ./src/UserDrv ./src/UserPort \
		./src/lvgl $(PKG_BUILD_DIR)/
endef

define Package/hlk-7621a-display/install
	$(INSTALL_DIR) $(1)/usr/bin $(1)/etc/config $(1)/etc/init.d
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/hlk-display $(1)/usr/bin/hlk-display
	$(INSTALL_CONF) ./files/hlk-display.conf $(1)/etc/config/hlk_display
	$(INSTALL_BIN) ./files/hlk-display.init $(1)/etc/init.d/hlk-display
endef

$(eval $(call BuildPackage,hlk-7621a-display))

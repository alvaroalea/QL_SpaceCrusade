# Para el Makefile del programa: include assets/assets.mk y depende de $(ASSET_BINS).
ASSET_DIR ?= assets
ASSET_BINS := $(foreach p,tiles sprites fuente ui iso comp bitmaps menus juego,$(ASSET_DIR)/build/$(p).bin)
$(ASSET_BINS): assets-build
.PHONY: assets-build
assets-build:
	$(MAKE) -C $(ASSET_DIR) paquetes

MB64_MAKER_TEXTURES := $(wildcard actors/mb64_*/*.png)

$(BUILD_DIR)/actors/mb64_maker.o: $(MB64_MAKER_TEXTURES:%.png=$(BUILD_DIR)/%.inc.c)

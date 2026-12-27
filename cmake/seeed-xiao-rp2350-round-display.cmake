#
# Seeed Studio Round Display for XIAO on XIAO RP2350 (240x240 GC9A01)
# https://www.seeedstudio.com/1-28-Round-Touch-Display-for-Seeed-Studio-XIAO-ESP32.html
# https://www.seeedstudio.com/Seeed-XIAO-RP2350-p-5944.html
#
target_compile_definitions(firmware PRIVATE
    MIPI_DISPLAY_PIN_CS=27
    MIPI_DISPLAY_PIN_DC=5
    MIPI_DISPLAY_PIN_RST=-1
    # Remember also the mechanical switch on the display
    MIPI_DISPLAY_PIN_BL=0
    MIPI_DISPLAY_PIN_CLK=2
    MIPI_DISPLAY_PIN_MOSI=3
    MIPI_DISPLAY_PIN_MISO=-1
    MIPI_DISPLAY_PIN_POWER=-1
    MIPI_DISPLAY_PIN_TE=-1

    MIPI_DISPLAY_SPI_PORT=spi0
    MIPI_DISPLAY_SPI_CLOCK_SPEED_HZ=75000000

    MIPI_DISPLAY_PIXEL_FORMAT=MIPI_DCS_PIXEL_FORMAT_16BIT
    MIPI_DISPLAY_ADDRESS_MODE=MIPI_DCS_ADDRESS_MODE_BGR
    MIPI_DISPLAY_WIDTH=240
    MIPI_DISPLAY_HEIGHT=240
    MIPI_DISPLAY_OFFSET_X=0
    MIPI_DISPLAY_OFFSET_Y=0
    MIPI_DISPLAY_INVERT=1

    # This board needs a custom init sequence
    MIPI_DISPLAY_INIT_HEADER=\"gc9a01.h\"
)

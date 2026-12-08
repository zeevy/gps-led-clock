/******************************************************************
 A library for controling a set of 8x8 LEDs with a MAX7219 or
 MAX7221 displays.

 This is a plugin for Adafruit's core graphics library, providing
 basic graphics primitives (points, lines, circles, etc.).
 You need to download and install Adafruit_GFX to use this library.

 Adafruit invests time and resources providing this open
 source code, please support Adafruit and open-source hardware
 by purchasing products from Adafruit!

 Written by Mark Ruys, 2013.
 BSD license, check license.txt for more information.
 All text above must be included in any redistribution.

 Datasheet: http://datasheets.maximintegrated.com/en/ds/MAX7219-MAX7221.pdf

 ******************************************************************/

#ifndef Max72xxPanel_h
#define Max72xxPanel_h

#if (ARDUINO >= 100)
  #include <Arduino.h>
#else
  #include <WProgram.h>
  #include "pins_arduino.h"
#endif

// Most 8x8 displays one panel can drive. The buffers are fixed arrays of this
// size, so the panel takes no heap. The clock has 4 in a row (32x8).
#ifndef MAX72XX_MAX_DISPLAYS
#define MAX72XX_MAX_DISPLAYS 4
#endif

class Max72xxPanel : public Adafruit_GFX {

public:

  /*
   * Create a new controler
   * Parameters:
   * csPin		pin for selecting the device
   * hDisplays  number of displays horizontally
   * vDisplays  number of displays vertically
   * hDisplays * vDisplays must not be more than MAX72XX_MAX_DISPLAYS.
   */
  Max72xxPanel(byte csPin, byte hDisplays=1, byte vDisplays=1);

  /*
   * Use another CS pin, for a pin set at run time. Call it before begin().
   */
  void setCsPin(byte csPin) { SPI_CS = csPin; }

  /*
   * Set up the CS pin and the displays, and switch them on with a
   * blank screen. Start the SPI bus (SPI.begin()) before calling this.
   */
  void begin();

  /*
   * Send the settings (display on, brightness, all 8 rows) to every
   * display again. A display that resets after a power dip or a glitch
   * on the wires goes blank and stays blank. Call this now and then to
   * bring it back. It does not change what is shown.
   */
  void resendSettings();

	/*
	 * Define how the displays are ordered. The first display (0)
	 * is the one closest to the Arduino.
	 */
	void setPosition(byte display, byte x, byte y);

	/*
	 * Define if and how the displays are rotated. The first display
	 * (0) is the one closest to the Arduino. rotation can be:
	 *   0: no rotation
	 *   1: 90 degrees clockwise
	 *   2: 180 degrees
	 *   3: 90 degrees counter clockwise
	 */
	void setRotation(byte display, byte rotation);

	/*
	 * Implementation of Adafruit's setRotation(). Probably, you don't
	 * need this function as you can achieve the same result by using
	 * the previous two functions.
	 */
	void setRotation(byte rotation);

  /*
   * Draw a pixel on your canvas. Note that for performance reasons,
   * the pixels are not actually send to the displays. Only the internal
   * bitmap buffer is modified.
   */
  void drawPixel(int16_t x, int16_t y, uint16_t color);

  /*
   * Whether a pixel is on in the bitmap buffer: what the displays show
   * after the next write(). Used by the web UI's live view.
   */
  bool getPixel(int16_t x, int16_t y);

  /*
   * As we can do this much faster then setting all the pixels one by
   * one, we have a dedicated function to clear the screen.
   * The color can be 0 (blank) or non-zero (pixel on).
   */
  void fillScreen(uint16_t color);

  /*
   * Set the shutdown (power saving) mode for the device
   * Paramaters:
   * status	If true the device goes into power-down mode. Set to false
   *		for normal operation.
   */
  void shutdown(boolean status);

  /*
   * Set the brightness of the display.
   * Paramaters:
   * intensity	the brightness of the display. (0..15)
   */
  void setIntensity(byte intensity);

  /*
   * After you're done filling the bitmap buffer with your picture,
   * send it to the display(s).
   */
  void write();
  // Keep the text write() of Adafruit_GFX and Print. Without this, the write()
  // above hides them, and the ESP32 compiler in CI warns about it.
  using Adafruit_GFX::write;

private:
  byte SPI_CS; /* SPI chip selection */
  byte intensity; /* brightness, kept so resendSettings() can send it again */

  /* Where a pixel is in the bitmap buffer: its byte, and its bit in val.
   * NULL for a pixel outside the canvas. */
  byte *locate(int16_t x, int16_t y, byte *val);

  /* Send out a single command to the device */
  void spiTransfer(byte opcode, byte data=0);

  /* The led status of each display, 8 bytes per display */
  byte bitmap[MAX72XX_MAX_DISPLAYS * 8];
  byte bitmapSize;

  byte hDisplays;
  byte matrixPosition[MAX72XX_MAX_DISPLAYS];
  byte matrixRotation[MAX72XX_MAX_DISPLAYS];
};

#endif	// Max72xxPanel_h




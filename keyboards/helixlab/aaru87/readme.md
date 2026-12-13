# AARU87

![AARU87](https://i.imgur.com/BJQpjWu.jpeg)

*A short description of the keyboard/project*

* Keyboard Maintainer: [Rafale77](https://github.com/Rafale77)
* Hardware Supported: *The PCBs, controllers supported*
* Hardware Availability: *Links to where you can find this hardware*

Make example for this keyboard (after setting up your build environment):

    qmk compile -kb helixlab/aaru87/hotswap -km via

See the [build environment setup](https://docs.qmk.fm/#/getting_started_build_tools) and the [make instructions](https://docs.qmk.fm/#/getting_started_make_guide) for more information. Brand new to QMK? Start with our [Complete Newbs Guide](https://docs.qmk.fm/#/newbs).

## Bootloader

Enter the bootloader in 3 ways:

* **Bootmagic reset**: Hold down the key at (0,0) in the matrix (usually the top left key or Escape) and plug in the keyboard
* **Physical reset button**: Briefly press the button on the back of the PCB - some may have pads you must short instead
* **Keycode in layout**: Press the key mapped to `QK_BOOT` if it is available

## Settings reset

Holding the bootmagic key at power-up only enters the bootloader. It does not erase the EEPROM, so flashing through it keeps the saved settings.

To erase all settings (keymap and lighting) and restart with the defaults, hold **Fn**, then hold **Backspace**. After 1.5 seconds the combination is recognised and the Backspace LED starts blinking red. If you keep holding Backspace for 3 more seconds, the LED turns solid red for a second and then the keyboard erases its settings and restarts. Letting go at any point cancels, including once the LED is solid red. This is the `rafale77/eeprom_reset` module. The combination is fixed in the firmware (`rafale77/physical_chords` module, matrix positions), so reassigning those keys in VIA does not affect it. The R100 uses the same combination.

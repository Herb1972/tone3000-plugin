The built-in effects of the `effect-blocks` branch (v0.0.9), kept as the
reference `pedal_tests.cpp` compares the JSFX pedals with. Only change: they
compute in double, as JSFX does. In single precision the LFO phase and the
delay times drift by a few thousandths of a sample, which is inaudible but
hides everything below about -30 dB of difference.

#!/bin/sh
# Play the test with a headset on the screen. The numbers are frames, see `hands` in src/main.blood.
# play.sh PROGRAM
B2D_VR=both B2D_KEYS="101:@300,350 110:+click 114:-click 126:+second 130:1 136:+W 168:-W 172:@200,350 182:-second" exec "$1"

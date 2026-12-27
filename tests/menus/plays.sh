#!/bin/sh
# Play the pages of the test program by script, with each kind of input, and compare what the program says at the end.
# plays.sh PROGRAM
bad=0
t() {
	got=$(B2D_KEYS="$2" B2D_SHOT=$3:menus-$4.png "$P" "$4" 2>menus.err)
	[ "$got" = "$1" ] || { bad=1; echo "menus $4, $2"; echo "  is:     $got"; echo "  should: $1"; }
}
P=$1
t "settings Ada Lovelace 2 2 70 90 true 2 | " "5:E 8:E 12:Down 20:Down 26:Return 32:' Lovelace' 40:Return" 60 settings
t "settings Ad 2 2 70 90 true 2 | " "5:E 8:E 12:Down 20:Down 26:Return 32:Backspace 40:Escape" 60 settings
t "title Ada 0 2 70 90 true 2 | " "10:Escape" 40 settings
t "settings Ada 0 2 75 90 true 2 | " "10:Down 16:Down 22:Right" 40 settings
t "settings Ada 1 3 70 90 true 2 | " "10:pad:RightShoulder 16:pad:Down 22:pad:Down 28:pad:Right" 50 settings
t "settings Ada 0 2 70 90 false 2 | " "10:touch@600,420" 50 settings
t "bag Ada 0 2 70 90 true 2 | carried 0.6 to 0.20" "2:@440,300 5:+click 8:@500,310 12:@600,450 20:-click" 50 bag
t "bag Ada 0 2 70 90 true 2 | carried 0.6 to 0.20" "5:+touch@440,300 8:move@500,310 12:move@600,450 20:-touch@600,450" 50 bag
t "lobby Ada 0 2 70 90 true 2 | join 2" "5:@854,452 9:click" 40 lobby
t "lobby Ada 0 2 70 90 true 2 | " "5:@854,506 9:click" 40 lobby
t "title Ada 0 2 70 90 true 2 | continue" "10:Return" 40 title
t "hud Ada 0 2 70 90 true 2 | map" "5:@1180,40 9:click" 40 hud
exit $bad

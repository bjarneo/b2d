#!/bin/sh
# Two computers that are not there, with a switch between them: network namespaces of Linux. A host is on one of them and a guest
# on the other one, with firewalls, with a switch that stops broadcast, and with two cards. Give it the program `net`.
# It needs no rights, but it needs `unshare`, `ip`, `nsenter` and `nft`.
set -e
# Nothing of this test stays behind, also when it fails.
trap 'kill $(jobs -p) 2> /dev/null || true' EXIT
if [ -z "$WALLS" ]; then
    program=$(realpath "$1")
    WALLS=1 exec unshare -Urnm --fork --kill-child sh "$0" "$program"
fi
mount -t tmpfs none /run
ip link add bridge type bridge
ip link set bridge up
ip link set lo up
# A computer: its name, and its address on the switch.
computer() {
    unshare -n sleep 1000 & eval "$1=$!"
    eval "id=\$$1"
    while [ "$(readlink /proc/$id/ns/net)" = "$(readlink /proc/self/ns/net)" ]; do sleep 0.05; done
    nsenter -t "$id" -n ip link set lo up
    card "$1" "$2" bridge
}
card() {
    eval "id=\$$1"
    ip link add "v$1$3" type veth peer name "card$3" netns "$id"
    ip link set "v$1$3" master "$3"
    ip link set "v$1$3" up
    nsenter -t "$id" -n ip addr add "$2" dev "card$3" broadcast +
    nsenter -t "$id" -n ip link set "card$3" up
}
wall() {
    eval "id=\$$1"
    nsenter -t "$id" -n nft "add table inet w; add chain inet w in { type filter hook input priority 0; policy drop; }; add rule inet w in ct state established,related accept; add rule inet w in iif lo accept; add rule inet w in icmp type echo-request accept"
}
open() {
    eval "id=\$$1"
    nsenter -t "$id" -n nft delete table inet w
}
# The host is on the first computer, and the guest on the second one.
meet() {
    eval "a=\$$1; b=\$$2"
    # They never spoke with each other.
    for id in $a $b; do nsenter -t "$id" -n ip neigh flush all; done
    nsenter -t "$a" -n "$program" meet host & host=$!
    sleep "${3:-1}"
    nsenter -t "$b" -n "$program" meet guest || bad=1
    kill $host 2> /dev/null || true
    wait $host 2> /dev/null || true
}
program=$1 bad=
computer one 192.168.7.10/24
computer two 192.168.7.77/24
sleep 1
echo "no firewall:"; meet one two
wall two; echo "a firewall on the computer of the guest:"; meet one two
wall one; echo "a firewall on both:"; meet one two
open two; echo "a firewall on the computer of the host:"; meet one two
open one
nft 'add table bridge s; add chain bridge s f { type filter hook forward priority 0; }; add rule bridge s f ether type ip ether daddr ff:ff:ff:ff:ff:ff drop'
echo "a switch that stops broadcast:"; meet one two
wall one; wall two; echo "the same, with a firewall on both:"; meet one two
open one; open two
ip link add other type bridge; ip link set other up
card one 10.0.0.1/24 other
computer three 172.16.5.5/24
ip link set vthreebridge nomaster
ip link set vthreebridge master other
nsenter -t "$three" -n ip addr flush dev cardbridge
nsenter -t "$three" -n ip addr add 10.0.0.9/24 dev cardbridge broadcast +
sleep 1
echo "a host with two cards, and a guest on the second one:"; meet one three
echo "a guest with two cards, and a host on the second one:"; meet three one
[ -z "$bad" ] && echo "walls ok"

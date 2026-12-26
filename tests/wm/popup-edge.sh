# SPDX-License-Identifier: GPL-2.0-or-later
# A5: the exact pixel where a menu flips.
B=$1 N=$2; . "$(dirname "$0")/nest.sh"
client csd 3; echo map >&3; sleep .3; echo "geo 30 30" >&3; sleep .3; ctl windows | sed -n 2p | cut -f3
echo "popup 803 10" >&3; sleep .3; for a in "804 10" "10 575" "10 576"; do echo "repos $a" >&3; sleep .3; done; grep "popup at" $R/csd.out; finish

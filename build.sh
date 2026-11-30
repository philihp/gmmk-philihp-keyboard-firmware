#!/bin/sh
# Builds the firmware for both GMMK Pro ANSI revisions and copies the .bin
# files to firmware/.
#
# Needs a QMK setup (https://docs.qmk.fm/newbs_getting_started):
#   brew install qmk/qmk/qmk && qmk setup
# QMK_HOME defaults to ~/qmk_firmware.
set -eu
REPO="$(cd "$(dirname "$0")" && pwd)"
QMK_HOME="${QMK_HOME:-$HOME/qmk_firmware}"

for REV in rev1 rev2; do
  KEYMAPS="$QMK_HOME/keyboards/gmmk/pro/$REV/ansi/keymaps"
  rm -rf "$KEYMAPS/philihp"
  ln -s "$REPO/keymap" "$KEYMAPS/philihp"
  (cd "$QMK_HOME" && qmk compile -kb "gmmk/pro/$REV/ansi" -km philihp)
  cp "$QMK_HOME/gmmk_pro_${REV}_ansi_philihp.bin" "$REPO/firmware/"
done
echo "Built firmware/gmmk_pro_rev1_ansi_philihp.bin and firmware/gmmk_pro_rev2_ansi_philihp.bin"

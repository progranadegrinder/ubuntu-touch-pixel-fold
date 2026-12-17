#!/bin/sh
# Copy the built Waydroid images (this directory's images/) to the phone.
# Stop Waydroid on the phone first, see README.md, "Updating the image".
# Usage: sh install-to-phone.sh [phone]   (default phone: phablet@192.168.1.118)
set -eu
PHONE=${1:-phablet@192.168.1.118}
HERE=$(cd "$(dirname "$0")" && pwd)
for f in system.img vendor.img; do
    [ -s "$HERE/images/$f" ] || { echo "missing images/$f - build first"; exit 1; }
done
ls -lh "$HERE/images/"
ssh "$PHONE" 'mkdir -p ~/waydroid-images'
scp "$HERE/images/system.img" "$HERE/images/vendor.img" "$PHONE":waydroid-images/
echo
echo "Images copied. Next: README.md, \"Updating the image\", from step 5 on."
echo "First installation only, on the phone:"
echo "  sudo ln -sfn /home/phablet/waydroid-images /etc/waydroid-extra/images"
echo "  sudo waydroid init -f"

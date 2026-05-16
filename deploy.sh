#!/bin/bash
echo "Syncing source..."

rsync -avz --no-times --delete \
  --exclude bin/ \
  --exclude obj/ \
  --exclude .git/ \
  --exclude .claude/ \
  "/Users/joseconchello/Desktop/My Documents/code/openframework-exp/" \
  conc@192.168.0.26:~/openFrameworks/apps/myApps/FireplaceWaterfall/

echo "Building on Pi..."
ssh conc@192.168.0.26 "cd ~/openFrameworks/apps/myApps/FireplaceWaterfall && make -j4"

echo "Done!"
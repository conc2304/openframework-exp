#!/bin/bash
echo "Syncing source..."
rsync -avz --delete \
--exclude bin/ \
--exclude obj/ \
/Users/joseconchello/Documents/of_v0.12.1_osx_release/apps/myApps/FireplaceWaterfall/ \
conc@192.168.0.26:~/openFrameworks/apps/myApps/FireplaceWaterfall/

echo "Building on Pi..."
ssh conc@192.168.0.26 "cd ~/openFrameworks/apps/myApps/FireplaceWaterfall && make -j4"

echo "Done!"
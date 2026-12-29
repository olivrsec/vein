#!/bin/sh
# Starts the hidden display the other scripts here use. Needs Xvfb.
exec Xvfb :77 -screen 0 1920x1080x24 -nolisten tcp -dpi 96 -noreset

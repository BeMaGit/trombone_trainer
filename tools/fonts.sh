#!/bin/sh
# rsvg-convert finds Barlow in assets/fonts through this fontconfig file
cat > "$1" <<X
<?xml version="1.0"?><!DOCTYPE fontconfig SYSTEM "fonts.dtd">
<fontconfig><dir>$2</dir><cachedir>${TMPDIR:-/tmp}/tt-fc</cachedir></fontconfig>
X

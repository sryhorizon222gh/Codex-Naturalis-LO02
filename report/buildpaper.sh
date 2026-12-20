#!/bin/sh
set -eu
cd "$(dirname "$0")"
export LC_ALL=en_US.UTF-8
mkdir -p build
latexmk -xelatex -halt-on-error -interaction=nonstopmode main.tex >build/run.log 2>&1 || { tail -35 build/run.log; exit 1; }
grep -E 'Overfull|Missing character|undefined|Warning' build/main.log | head -22
pdfinfo build/main.pdf | grep Pages

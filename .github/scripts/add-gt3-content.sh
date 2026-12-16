#!/bin/bash
# Merge gt3-content/{karts,tracks} into the generated Android assets and
# rebuild assets/files.txt (the game extracts exactly what that list names).
set -e
cd "$(dirname "$0")/../../android"
test -d assets/data || { echo "assets/data missing"; exit 1; }
for kind in karts tracks; do
  mkdir -p "assets/data/$kind"
  for d in ../gt3-content/$kind/*/; do
    name=$(basename "$d")
    rm -rf "assets/data/$kind/$name"
    cp -a "$d" "assets/data/$kind/$name"
    echo "added $kind/$name"
  done
done
# The generated-assets cache is older than our data/ edits, so refresh these here.
for f in kart_characteristics.xml stk_config.xml; do cp -f ../data/$f assets/data/$f; done

mkdir -p assets/data/gui/icons
cp -a ../gt3-content/gui/. assets/data/gui/icons/

find assets/* -type d ! -path assets/files.txt | sort | sed 's/$/\//' > tmp1.txt
find assets/* -type f ! -name files.txt ! -name has_assets.txt | sort > tmp2.txt
cat tmp1.txt tmp2.txt | sort | sed 's#^assets/##' > assets/files.txt
rm tmp1.txt tmp2.txt
grep -c "gt3" assets/files.txt

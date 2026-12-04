set -eu
cd /home/browser
cp /diag/residency /diag/timer /tmp/
export HOME=/home/browser
{
 echo 'main /opt/chromium/chrome'
 LD_TRACE_LOADED_OBJECTS=1 /opt/chromium/chrome | awk '$2=="=>" && $3 ~ /^\// {print "libs",$3}'
 for file in /opt/chromium/*.pak /opt/chromium/icudtl.dat /opt/chromium/locales/en-US.pak; do
   if [ -f "$file" ]; then echo "data $file"; fi
 done
} |sort -u >/tmp/files
n=0
for group in prime "$@"; do
 echo "CASE $n $group"
 if [ "$group" != prime ];then /tmp/residency "$group" </tmp/files; fi
 setpriv --reuid=1000 --regid=1000 --clear-groups /tmp/timer /opt/chromium/chrome --headless --disable-features=WebUIOmniboxPopup,WebUIOmniboxAimPopup --disable-gpu-shader-disk-cache --user-data-dir=/tmp/profile-$n --dump-dom file:///fixtures/calc.html >/tmp/result
 grep -Fq '<output>42</output>' /tmp/result
 grep '^FRAME_NS ' /tmp/result
 n=$((n+1))
done

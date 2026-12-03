"""Stage the exact upstream files used by the optional offline checks."""
import hashlib
import io
from pathlib import Path
import sys
import tarfile
from urllib.request import urlopen

destination = Path(sys.argv[1])
wpt = "https://raw.githubusercontent.com/web-platform-tests/wpt/aa88367bab5a46e2064e198fe0c18f6623771cdc/"
assets = {
    "resources/testharness.js": "7a108d7cfa98ac413ddb38f82fd509fb2037dfcc25ccf466567520cbb6bdf1fa",
    "resources/testharnessreport.js": "3777176fc736b0a78cf7617b9613b220f635daae7536ec7ebb99c61dbb525aae",
    "css/css-font-loading/fontface-invalid-arraybuffer.html": "051b607fcf698074e2d48c372093eafabc9e5626cdce7720da19159fa440b627",
    "css/css-font-loading/fontfacesetloadevent-constructor.html": "9f20d8223184ece7c7487bae14a02ba387d67469fcd86f5c44d825da343ca7d7",
    "LICENSE.md": "5fac07febb0e2a97fb0d7b0def149ec08b642e1ba4b9c345283ab1cbd2af6570",
}


def fetch(url, expected):
    with urlopen(url, timeout=30) as response:
        data = response.read()
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError(f"Unexpected checksum for {url}")
    return data


for name, digest in assets.items():
    path = destination / name
    path.parent.mkdir(exist_ok=True, parents=True)
    path.write_bytes(fetch(wpt + name, digest))
package = fetch("https://registry.npmjs.org/@fingerprintjs/botd/-/botd-2.0.0.tgz",
                "0bd58c59ee27d9bd6e355a2803a76b81bcdb7683b031ac7b6200346ee4a84af7")
with tarfile.open(fileobj=io.BytesIO(package)) as npm:
    for entry, name in [("dist/botd.esm.js", "botd.js"), ("LICENSE", "BotD-LICENSE")]:
        (destination / name).write_bytes(npm.extractfile("package/" + entry).read())

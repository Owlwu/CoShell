"""Optional regeneration. Normal C++ builds use the checked-in table."""
import hashlib
from pathlib import Path
import unicodedata
from urllib.request import urlopen

rev = "056e333e26926c3f532519264ec32a6c71aafed2"
sha = "57f110a03bf8f67a445fc3be2f61dad87bef172f2e9a73ebc3519a2e938d6d0f"
root = Path(__file__).resolve().parents[1]
source = root / "build/pinyin.txt"
data = source.read_bytes() if source.exists() else urlopen(
    f"https://raw.githubusercontent.com/mozillazg/pinyin-data/{rev}/pinyin.txt",timeout=30
).read()
if hashlib.sha256(data).hexdigest() != sha:
    raise ValueError("Unexpected pinyin-data checksum")
table = [0]*(0xa000-0x3400)
words = {"":0}
for line in data.decode("utf8").splitlines():
    if not line.startswith("U+"):
        continue
    code, values = line.split(": ",1)
    index = int(code[2:],16)-0x3400
    if not 0 <= index < len(table):
        continue
    raw = values.split()[0].split(",")[0]
    word = unicodedata.normalize("NFD",raw).replace("u\u0308","v").encode("ascii","ignore").decode()
    table[index] = words.setdefault(word,len(words))

with (root / "vendor/pinyin.inc").open("w",encoding="ascii",newline="\n") as out:
    print("// Derived from mozillazg/pinyin-data 0.16.1. See pinyin.LICENSE and make_pinyin.py.",file=out)
    print('constexpr const wchar_t* syllables[] = {',file=out)
    for word in words:
        print(f'L"{word}",',file=out)
    print('};\nconstexpr unsigned short han[] = {',file=out)
    for i in range(0,len(table),24):
        print(",".join(map(str,table[i:i+24]))+",",file=out)
    print("};",file=out)
print(sum(bool(x) for x in table), "characters")

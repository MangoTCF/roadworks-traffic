from pathlib import Path
import sys
import pefile
# Private mapped image, named by PE timestamp so several game builds can be tested.
pe = pefile.PE(sys.argv[1])
out = Path(__file__).resolve().parents[1] / 'analysis' / f'image-{pe.FILE_HEADER.TimeDateStamp:08x}.bin'
out.parent.mkdir(exist_ok=True)
out.write_bytes(pe.get_memory_mapped_image())
print('Created local test fixture:', out)

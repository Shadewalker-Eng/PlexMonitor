import hashlib
import importlib.util
from pathlib import Path
import struct

spec=importlib.util.spec_from_file_location('personalize',Path(__file__).resolve().parents[1]/'Personalize.py')
module=importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
payload=module.MARKER+bytes(512-len(module.MARKER))
header=bytearray(24)
header[0]=0xe9; header[1]=1; header[23]=1
image=header+struct.pack('<II',0x3ffb0000,len(payload))+payload
while len(image)%16 != 15:
    image+=b'\0'
checksum=0xef
for value in payload:
    checksum^=value
image+=bytes([checksum])
image+=hashlib.sha256(image).digest()
settings=dict(ssid='Fixture WiFi',password='fixture-password',host='192.168.1.10:8787',key='A'*48)
result=module.personalize(image,settings)
module.inspect_image(result)
assert b'Fixture WiFi\0' in result and b'fixture-password\0' in result
assert len(result)==len(image) and result[-32:]!=image[-32:]
assert module.personalize(result,settings)==result
bad=dict(settings,password='x'*65)
try:
    module.personalize(image,bad)
    raise RuntimeError('Oversized password accepted')
except AssertionError:
    pass
corrupt=bytearray(result); corrupt[60]^=1
try:
    module.inspect_image(corrupt)
    raise RuntimeError('Corrupt image accepted')
except AssertionError:
    pass
print('PASS: settings slot population, image length, checksum/digest repair, repeatability, overflow rejection, corruption rejection.')

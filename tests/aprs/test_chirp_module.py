#!/usr/bin/env python3
"""Exercise the real driver code with a simulated CHIRP/serial environment.
This does not substitute for installing CHIRP and cloning a physical radio.
"""
import importlib.util
from pathlib import Path
import sys
import types

root=Path(__file__).resolve().parents[2]
def mod(name, **attrs):
    module=types.ModuleType(name)
    module.__dict__.update(attrs)
    sys.modules[name]=module
    return module
class RadioError(Exception): pass
class InvalidValueError(Exception): pass
class MemoryMapBytes:
    def __init__(self,data):self.data=bytearray(data)
    def __getitem__(self,key):return bytes(self.data[key]) if isinstance(key,slice) else self.data[key]
    def __setitem__(self,key,value):self.data[key:key+len(value)]=value
mod("wx")
mod("chirp",
    chirp_common=mod("chirp.chirp_common",CloneModeRadio=object,PowerLevel=lambda *a,**k:a,Status=types.SimpleNamespace),
    directory=mod("chirp.directory",register=lambda cls:cls),
    bitwise=mod("chirp.bitwise"),memmap=mod("chirp.memmap",MemoryMapBytes=MemoryMapBytes),
    errors=mod("chirp.errors",RadioError=RadioError),util=mod("chirp.util"))
mod("chirp.settings",**{n:object for n in ("RadioSetting","RadioSettingGroup","RadioSettingValueBoolean","RadioSettingValueList","RadioSettingValueInteger","RadioSettingValueString","RadioSettings")},InvalidValueError=InvalidValueError)
spec=importlib.util.spec_from_file_location("aprs_chirp",root/"GOGUFW_APRS_Messenger_v0.3.1_chirp_module.py")
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
p=bytearray(128);p[1:4]=bytes((1,1,1));p[12:14]=(0x3fff).to_bytes(2,"little");p[15:17]=b"/[";p[122:124]=bytes((0xa0,0xc1));p[124:128]=(144800).to_bytes(4,"little")
orig=bytearray(p)
for name,value in [("aprs_call","TA4CCG"),("aprs_ssid",3),("aprs_enabled",1),("aprs_path",2),("aprs_preview",2),("aprs_lat","3746.50N"),("aprs_lon","03031.00E"),("aprs_position_valid",1),("aprs_comment","Test CHIRP"),("aprs_freq",145825),("aprs_call_tone",4),("aprs_call_volume",0)]:
    m._aprs_set(p,name,value);assert m._aprs_field(p,name)==value,(name,value,m._aprs_field(p,name))
for i in range(188):
    m._aprs_set(p,"aprs_symbol",i);assert m._aprs_field(p,"aprs_symbol")==i
for i in range(13):
    m._aprs_set(p,"aprs_filter_%d"%i,0);assert m._aprs_field(p,"aprs_filter_%d"%i)==0
assert m._aprs_field(p,"aprs_preview")==2 and int.from_bytes(p[12:14],"little")==0xe000
assert len(m.APRS_SYMBOL_CHOICES)==188 and m.KEYACTIONS_LIST[23]=="APRS BEACON" and m.KEYACTIONS_LIST[26]=="APRS LOG"
for name,value in [("aprs_call","BAD-5"),("aprs_lat","9160.00N"),("aprs_lon","18100.00E")]:
    try:m._aprs_set(p,name,value)
    except InvalidValueError:pass
    else:raise AssertionError(name)
# Simulated radio: preserve live settings not edited in the uploaded image.
wire=bytearray([255])*m.MEM_SIZE
wire[m.APRS_ADDRESS:m.APRS_ADDRESS+128]=orig
read_calls=[];write_calls=[]
def read(port,addr,n):
    read_calls.append((addr,n));return bytes(wire[addr:addr+n])
def write(port,data,addr):
    write_calls.append((addr,len(data)));wire[addr:addr+len(data)]=data;return True
m._sayhello=lambda port:"GOGUFW APRS"
m._readmem=read;m._writemem=write;m._resetradio=lambda port:None
radio=m.UVK5RadioEgzumer();radio.pipe=types.SimpleNamespace();radio.status_fn=lambda *a:None
radio.upload_calibration=False
radio._mmap=m.do_download(radio);radio.get_mmap=lambda:radio._mmap
radio.metadata={}
assert not any(0xe000<=addr<0xf000 for addr,_ in read_calls)
radio._aprs_set_setting("aprs_call","TA4CCG")
radio._aprs_set_setting("aprs_filter_11",0)
radio._aprs_set_setting("aprs_preview",2)
# Change the live radio since download: the edited Mic-E bit must not replace NMEA.
live=bytearray(orig);m._aprs_set(live,"aprs_filter_12",0);m._aprs_set(live,"aprs_ssid",9)
wire[m.APRS_ADDRESS:m.APRS_ADDRESS+128]=live
assert m.do_upload(radio)
out=m._aprs_require(wire[m.APRS_ADDRESS:m.APRS_ADDRESS+128])
assert m._aprs_field(out,"aprs_call")=="TA4CCG" and m._aprs_field(out,"aprs_ssid")==9
assert m._aprs_field(out,"aprs_filter_11")==m._aprs_field(out,"aprs_filter_12")==0
assert m._aprs_field(out,"aprs_preview")==2 and write_calls.count((m.APRS_ADDRESS,128))==1
assert not any(0xe000<=a<0xf000 for a,_ in write_calls)
# No profile mutation when the user didn't edit APRS settings.
write_calls.clear();assert m.do_upload(radio);assert not any(a==m.APRS_ADDRESS for a,_ in write_calls)
# Wrong firmware must fail before writing even normal channel/config blocks.
wire[m.APRS_ADDRESS+122]=255;write_calls.clear()
try:m.do_upload(radio)
except RadioError:pass
else:raise AssertionError("unsupported firmware accepted")
assert not write_calls
print("PASS: CHIRP driver import (stubs), all APRS fields/188 symbols/13 filters, validation, virtual alias, merge, readback, wrong-firmware guard")

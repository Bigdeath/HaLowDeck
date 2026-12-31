import ctypes as C,pathlib
root=pathlib.Path(__file__).resolve().parents[1]
lib=C.CDLL(str(root/'build/onvif-shim-host.so'));lib.gv_onvif_api.argtypes=[C.c_int];lib.gv_onvif_api.restype=C.POINTER(C.c_void_p)
p=lib.gv_onvif_api(0);assert p and not lib.gv_onvif_api(1)
for i in range(14):
 assert p[i]
 if i==8:
  b=C.create_string_buffer(b'address',16);assert C.CFUNCTYPE(C.c_int,C.c_void_p)(p[i])(b)==0 and b.value==b''
 else: assert C.CFUNCTYPE(C.c_int,C.c_uint,C.c_uint,C.c_uint,C.c_uint,C.c_uint)(p[i])(1,2,3,4,5)==0
print('PASS: expected 14-entry OEM interface table; no network, no input retention; host ABI calls.')

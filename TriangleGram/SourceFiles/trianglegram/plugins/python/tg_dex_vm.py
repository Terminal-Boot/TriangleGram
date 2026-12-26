import io
import json
import math
import os
import struct
import threading
import zipfile

import tg_dex
import tg_java
from tg_java import JavaObject


_PRIM_MAP = {
    "V": "void",
    "Z": "boolean",
    "B": "byte",
    "S": "short",
    "C": "char",
    "I": "int",
    "J": "long",
    "F": "float",
    "D": "double",
}

_WIDE = ("J", "D")


def _desc_to_java(desc):
    if not desc:
        return "java.lang.Object"
    arr = 0
    while desc.startswith("["):
        arr += 1
        desc = desc[1:]
    if desc in _PRIM_MAP:
        base = _PRIM_MAP[desc]
    elif desc.startswith("L") and desc.endswith(";"):
        base = desc[1:-1].replace("/", ".")
    else:
        base = desc.replace("/", ".")
    return base + ("[]" * arr)


def _java_to_desc(name):
    name = str(name)
    for k, v in _PRIM_MAP.items():
        if name == v:
            return k
    if name.endswith("[]"):
        return "[" + _java_to_desc(name[:-2])
    return "L" + name.replace(".", "/") + ";"


def _s(value, bits):
    sign = 1 << (bits - 1)
    return (value & (sign - 1)) - (value & sign)


def _sleb(data, off):
    result, shift = 0, 0
    while True:
        b = data[off]
        off += 1
        result |= (b & 0x7F) << shift
        shift += 7
        if b < 0x80:
            if shift < 32 and (b & 0x40):
                result |= -(1 << shift)
            return result, off


def _i32(v):
    if v is None:
        return 0
    if isinstance(v, bool):
        return 1 if v else 0
    if isinstance(v, float):
        return struct.unpack("<i", struct.pack("<f", v))[0]
    v = int(v) & 0xFFFFFFFF
    return v - 0x100000000 if v >= 0x80000000 else v


def _u32(v):
    return _i32(v) & 0xFFFFFFFF


def _i64(v):
    if v is None:
        return 0
    if isinstance(v, bool):
        return 1 if v else 0
    if isinstance(v, float):
        return struct.unpack("<q", struct.pack("<d", v))[0]
    v = int(v) & 0xFFFFFFFFFFFFFFFF
    return v - 0x10000000000000000 if v >= 0x8000000000000000 else v


def _u64(v):
    return _i64(v) & 0xFFFFFFFFFFFFFFFF


def _f32(v):
    if v is None:
        return 0.0
    if isinstance(v, float):
        return float(v)
    if isinstance(v, int) and not isinstance(v, bool):
        return struct.unpack("<f", struct.pack("<I", v & 0xFFFFFFFF))[0]
    return float(v)


def _f64(v):
    if v is None:
        return 0.0
    if isinstance(v, float):
        return float(v)
    if isinstance(v, int) and not isinstance(v, bool):
        return struct.unpack("<d", struct.pack("<Q", v & 0xFFFFFFFFFFFFFFFF))[0]
    return float(v)


def _div_trunc(a, b):
    if b == 0:
        raise ZeroDivisionError("division by zero")
    q = abs(a) // abs(b)
    return -q if (a < 0) ^ (b < 0) else q


def _rem_trunc(a, b):
    if b == 0:
        raise ZeroDivisionError("division by zero")
    r = abs(a) % abs(b)
    return -r if a < 0 else r


def _default_val(desc):
    if desc == "Z":
        return False
    if desc in ("F", "D"):
        return 0.0
    if desc in ("B", "S", "C", "I", "J"):
        return 0
    return None


def _coerce_arg(v, desc):
    if desc == "Z":
        return bool(v)
    if desc == "I":
        return _i32(v)
    if desc == "J":
        return _i64(v)
    if desc == "B":
        return ((_i32(v) + 128) & 0xFF) - 128
    if desc == "S":
        return ((_i32(v) + 32768) & 0xFFFF) - 32768
    if desc == "C":
        if isinstance(v, str) and v:
            return ord(v[0])
        return _i32(v) & 0xFFFF
    if desc == "F":
        return _f32(v)
    if desc == "D":
        return _f64(v)
    if type(v) is int and v == 0:
        return None
    return v


def _is_zero(v):
    return v is None or v is False or (type(v) is int and v == 0)


def _decode_encoded_value(dex, data, pos):
    header = data[pos]
    pos += 1
    vtype = header & 0x1F
    varg = (header >> 5) & 0x07
    if vtype == 0x1E:
        return None, pos
    if vtype == 0x1F:
        return bool(varg), pos
    if vtype == 0x1C:
        count, pos = dex._uleb(pos)
        arr = []
        for _ in range(count):
            val, pos = _decode_encoded_value(dex, data, pos)
            arr.append(val)
        return arr, pos
    if vtype == 0x1D:
        _, pos = dex._uleb(pos)
        size, pos = dex._uleb(pos)
        for _ in range(size):
            _, pos = dex._uleb(pos)
            _, pos = _decode_encoded_value(dex, data, pos)
        return None, pos
    nbytes = varg + 1
    raw = data[pos:pos + nbytes]
    pos += nbytes
    if vtype in (0x00, 0x02, 0x04, 0x06):
        val = int.from_bytes(raw, "little", signed=True)
        return val, pos
    if vtype == 0x03:
        return int.from_bytes(raw, "little", signed=False), pos
    if vtype == 0x10:
        padded = b"\x00" * (4 - nbytes) + raw
        return struct.unpack("<f", padded)[0], pos
    if vtype == 0x11:
        padded = b"\x00" * (8 - nbytes) + raw
        return struct.unpack("<d", padded)[0], pos
    idx = int.from_bytes(raw, "little", signed=False)
    if vtype == 0x17:
        return dex.strings[idx] if idx < len(dex.strings) else "", pos
    if vtype == 0x18:
        return dex.types[idx] if idx < len(dex.types) else "", pos
    return idx, pos


def _decode_static_values(dex, off):
    if not off:
        return []
    count, pos = dex._uleb(off)
    out = []
    for _ in range(count):
        val, pos = _decode_encoded_value(dex, dex.data, pos)
        out.append(val)
    return out


class _DexCode:
    __slots__ = ("regs", "ins", "outs", "units", "tries")

    def __init__(self, dex, off):
        data = dex.data
        regs, ins, outs, tries_size, _debug, insns_size = struct.unpack_from("<HHHHII", data, off)
        self.regs = regs
        self.ins = ins
        self.outs = outs
        self.units = list(struct.unpack_from("<%dH" % insns_size, data, off + 16))
        self.tries = []
        if tries_size:
            tpos = off + 16 + insns_size * 2
            if insns_size & 1:
                tpos += 2
            raw_tries = []
            for _ in range(tries_size):
                start, count, h_off = struct.unpack_from("<IHH", data, tpos)
                tpos += 8
                raw_tries.append((start, start + count, h_off))
            handlers_base = tpos
            for start, end, h_off in raw_tries:
                pos = handlers_base + h_off
                size, pos = _sleb(data, pos)
                handlers = []
                for _ in range(abs(size)):
                    t_idx, pos = dex._uleb(pos)
                    addr, pos = dex._uleb(pos)
                    handlers.append((dex.types[t_idx], addr))
                catch_all = None
                if size <= 0:
                    catch_all, pos = dex._uleb(pos)
                self.tries.append((start, end, handlers, catch_all))


class _DexMethod:
    __slots__ = ("vm", "owner_desc", "name", "params", "ret", "flags", "code")

    def __init__(self, vm, owner_desc, name, params, ret, flags, code_off):
        self.vm = vm
        self.owner_desc = owner_desc
        self.name = name
        self.params = tuple(params)
        self.ret = ret
        self.flags = flags
        self.code = _DexCode(vm.dex, code_off) if code_off else None

    @property
    def is_static(self):
        return bool(self.flags & 0x8)


class _DexClassDef:
    def __init__(self, vm, cdef):
        dex = vm.dex
        cls_idx, access, super_idx, ifaces_off, _src, _ann, data_off, static_off = cdef
        self.vm = vm
        self.desc = dex.types[cls_idx]
        self.java_name = _desc_to_java(self.desc)
        self.access = access
        self.super_desc = dex.types[super_idx] if super_idx != 0xFFFFFFFF else "Ljava/lang/Object;"
        self.interfaces = tuple(dex._type_list(ifaces_off))
        self.static_fields = []
        self.instance_fields = []
        self.direct_methods = {}
        self.virtual_methods = {}
        self.all_methods = []
        self.static_values = _decode_static_values(dex, static_off)
        if data_off:
            pos = data_off
            counts = []
            for _ in range(4):
                v, pos = dex._uleb(pos)
                counts.append(v)
            for grp, dst in ((0, self.static_fields), (1, self.instance_fields)):
                idx = 0
                for _ in range(counts[grp]):
                    diff, pos = dex._uleb(pos)
                    flags, pos = dex._uleb(pos)
                    idx += diff
                    _fcls, fname, ftyp = dex.fields[idx]
                    dst.append((fname, ftyp, flags))
            for grp, table in ((2, self.direct_methods), (3, self.virtual_methods)):
                idx = 0
                for _ in range(counts[grp]):
                    diff, pos = dex._uleb(pos)
                    flags, pos = dex._uleb(pos)
                    code_off, pos = dex._uleb(pos)
                    idx += diff
                    _mcls, mname, (mparams, mret) = dex.methods[idx]
                    m = _DexMethod(vm, self.desc, mname, mparams, mret, flags, code_off)
                    table.setdefault(mname, []).append(m)
                    self.all_methods.append(m)


class _PendingHostInstance:
    __slots__ = ("cls",)

    def __init__(self, cls):
        self.cls = cls


_MONITORS = {}
_MONITORS_LOCK = threading.Lock()


def _monitor(obj):
    key = id(obj)
    with _MONITORS_LOCK:
        lock = _MONITORS.get(key)
        if lock is None:
            lock = threading.RLock()
            _MONITORS[key] = lock
        return lock


def _notify_desktop_bridge(java_name, method_name, args, result):
    try:
        import _extera
    except Exception:
        return
    if java_name == "com.textanimation.TextAnimationCore":
        fn = getattr(_extera, "set_text_anim_config", None)
        if fn is None:
            return
        if method_name == "startBridge":
            fn(json.dumps({"enabled": True}, ensure_ascii=False))
        elif method_name == "updateSettingsBridge" and args:
            try:
                data = json.loads(str(args[0] or "{}"))
                if isinstance(data, dict):
                    data["enabled"] = True
                    fn(json.dumps(data, ensure_ascii=False))
            except Exception:
                pass
        elif method_name == "onUnloadBridge":
            fn(json.dumps({"enabled": False}, ensure_ascii=False))
    elif java_name == "com.codex.exteragram.mediaduration.MediaDurationCore":
        fn = getattr(_extera, "set_media_sort_config", None)
        if fn is None:
            return
        if method_name == "startBridge":
            fn(json.dumps({"enabled": True}, ensure_ascii=False))
        elif method_name == "updateSettingsBridge" and args:
            try:
                data = json.loads(str(args[0] or "{}"))
                if isinstance(data, dict):
                    data["enabled"] = True
                    fn(json.dumps(data, ensure_ascii=False))
            except Exception:
                pass
        elif method_name == "onUnloadBridge":
            fn(json.dumps({"enabled": False}, ensure_ascii=False))


class DexVM:
    def __init__(self, raw_bytes, loader=None):
        self.dex = tg_dex._Dex(bytes(raw_bytes))
        self.loader = loader
        self.defs = {}
        self.classes = {}
        self._clinit_done = set()
        self._clinit_in_progress = set()
        for cdef in self.dex.class_defs:
            d = _DexClassDef(self, cdef)
            self.defs[d.desc] = d

    def get_class(self, desc_or_name, init=False):
        desc = desc_or_name if desc_or_name.startswith(("L", "[")) or desc_or_name in _PRIM_MAP else _java_to_desc(desc_or_name)
        if desc in self.classes:
            cls = self.classes[desc]
            if init:
                self._ensure_clinit(desc)
            return cls
        if desc in self.defs:
            cls = self._build_class(self.defs[desc])
            self.classes[desc] = cls
            if init:
                self._ensure_clinit(desc)
            return cls
        jname = _desc_to_java(desc)
        host = tg_java.lookup(jname)
        if host is None:
            host = tg_java.ensure_class(jname)
        return host

    def get_class_info(self, desc_or_name):
        desc = desc_or_name if desc_or_name.startswith(("L", "[")) or desc_or_name in _PRIM_MAP else _java_to_desc(desc_or_name)
        jname = _desc_to_java(desc)
        if desc in _PRIM_MAP:
            return tg_java.JavaClassInfo(jname, None)
        cls = self.get_class(desc, init=False)
        if isinstance(cls, tg_java.JavaClassInfo):
            return cls
        if isinstance(cls, type):
            info = tg_java.JavaClassInfo(jname, cls)
            if desc in self.defs and self.loader is not None:
                info._dex_loader = self.loader
                info.getClassLoader = lambda: self.loader
            return info
        return tg_java.JavaClassInfo(jname, type(cls))

    def _build_class(self, cdef):
        base = JavaObject
        if cdef.super_desc and cdef.super_desc != "Ljava/lang/Object;":
            sup = self.get_class(cdef.super_desc, init=False)
            if isinstance(sup, type):
                base = sup
        vm = self
        ns = {
            "_java_name": cdef.java_name,
            "_dex_vm": vm,
            "_dex_def": cdef,
            "_dex_fields": {n: t for n, t, _ in cdef.instance_fields},
        }
        for i, (fname, ftyp, _flags) in enumerate(cdef.static_fields):
            val = cdef.static_values[i] if i < len(cdef.static_values) else _default_val(ftyp)
            ns[fname] = val

        def _make_method(mname, is_static):
            def _wrapper(*args, **kwargs):
                vm._ensure_clinit(cdef.desc)
                if is_static:
                    m = vm._resolve_method(cdef.desc, mname, None, len(args), True)
                    res = vm.invoke_dex(m, None, list(args))
                    _notify_desktop_bridge(cdef.java_name, mname, args, res)
                    return res
                this_obj = args[0]
                call_args = list(args[1:])
                m = vm._resolve_method(getattr(type(this_obj), "_dex_def", cdef).desc, mname, None, len(call_args), False)
                return vm.invoke_dex(m, this_obj, call_args)
            _wrapper.__name__ = mname
            return staticmethod(_wrapper) if is_static else _wrapper

        seen_static = set()
        seen_inst = set()
        for m in cdef.all_methods:
            if m.name in ("<clinit>", "<init>"):
                continue
            if m.is_static and m.name not in seen_static:
                seen_static.add(m.name)
                ns[m.name] = _make_method(m.name, True)
            elif not m.is_static and m.name not in seen_inst:
                seen_inst.add(m.name)
                ns[m.name] = _make_method(m.name, False)

        def _dex_new_init(self, *args, **kwargs):
            vm._init_instance_fields(self, type(self))
            m = vm._resolve_method(cdef.desc, "<init>", None, len(args), False, direct=True)
            if m is not None:
                vm.invoke_dex(m, self, list(args))

        ns["__init__"] = _dex_new_init
        if self.loader is not None:
            loader = self.loader
            ns["getClassLoader"] = staticmethod(lambda: loader)
        short = cdef.java_name.rsplit(".", 1)[-1]
        cls = type(short, (base,), ns)
        return cls

    def _init_instance_fields(self, obj, cls):
        for b in reversed(cls.__mro__):
            fmap = b.__dict__.get("_dex_fields")
            if fmap:
                for fname, ftyp in fmap.items():
                    if fname not in obj.__dict__:
                        obj.__dict__[fname] = _default_val(ftyp)

    def _allocate_dex(self, desc):
        cls = self.get_class(desc, init=True)
        obj = object.__new__(cls)
        self._init_instance_fields(obj, cls)
        return obj

    def _ensure_clinit(self, desc):
        if desc in self._clinit_done or desc in self._clinit_in_progress:
            return
        cdef = self.defs.get(desc)
        if cdef is None:
            return
        self._clinit_in_progress.add(desc)
        try:
            if cdef.super_desc in self.defs:
                self._ensure_clinit(cdef.super_desc)
            clinit_list = cdef.direct_methods.get("<clinit>")
            if clinit_list:
                self.invoke_dex(clinit_list[0], None, [])
        finally:
            self._clinit_in_progress.discard(desc)
            self._clinit_done.add(desc)

    def _resolve_method(self, desc, name, params, argc, is_static, direct=False):
        cur = desc
        pt = tuple(params) if params is not None else None
        while cur and cur in self.defs:
            cdef = self.defs[cur]
            tables = (cdef.direct_methods, cdef.virtual_methods) if (direct or is_static) else (cdef.virtual_methods, cdef.direct_methods)
            matched = []
            for table in tables:
                for m in table.get(name, ()):
                    if m.is_static != is_static:
                        continue
                    if pt is not None and m.params == pt:
                        return m
                    matched.append(m)
            for m in matched:
                if len(m.params) == argc:
                    return m
            if matched:
                return matched[0]
            if direct and name == "<init>":
                break
            cur = cdef.super_desc
        return None

    def _call_host(self, owner_desc, mname, params, ret_desc, target, args, is_static):
        coerced = [_coerce_arg(v, d) for v, d in zip(args, params)]
        if mname == "<init>":
            if isinstance(target, _PendingHostInstance):
                cls = target.cls
                jname = _desc_to_java(owner_desc)
                if jname == "java.lang.Object":
                    return JavaObject()
                if jname == "java.lang.StringBuilder":
                    return tg_java.StringBuilder(*coerced)
                if jname == "java.util.ArrayList":
                    if len(coerced) == 1 and isinstance(coerced[0], int):
                        return tg_java.ArrayList()
                    return tg_java.ArrayList(coerced[0] if coerced else None)
                if jname == "java.util.HashMap":
                    if len(coerced) == 1 and isinstance(coerced[0], int):
                        return tg_java.HashMap()
                    return tg_java.HashMap(coerced[0] if coerced else None)
                try:
                    return cls(*coerced)
                except TypeError:
                    return cls()
            try:
                jname = _desc_to_java(owner_desc)
                if jname == "de.robv.android.xposed.XC_MethodHook":
                    target.priority = int(coerced[0]) if coerced else 50
                elif jname == "android.graphics.drawable.Drawable":
                    pass
            except Exception:
                pass
            return None

        jowner = _desc_to_java(owner_desc)

        if not is_static and isinstance(target, str):
            if mname == "length":
                return len(target)
            if mname == "isEmpty":
                return len(target) == 0
            if mname == "equals":
                return target == coerced[0]
            if mname == "charAt":
                return ord(target[int(coerced[0])])
            if mname in ("substring", "subSequence"):
                return target[int(coerced[0]):int(coerced[1])] if len(coerced) >= 2 else target[int(coerced[0]):]
            if mname == "toString":
                return target
            if mname == "startsWith":
                return target.startswith(str(coerced[0]))
            if mname == "endsWith":
                return target.endswith(str(coerced[0]))
            if mname == "contains":
                return str(coerced[0]) in target
            if mname == "indexOf":
                sub = chr(coerced[0]) if isinstance(coerced[0], int) else str(coerced[0])
                return target.find(sub, int(coerced[1]) if len(coerced) >= 2 else 0)
            if mname == "trim":
                return target.strip()
            if mname == "getClass":
                return tg_java.JavaClassInfo("java.lang.String", tg_java.String)

        if not is_static and isinstance(target, (bool, int, float)):
            if mname in ("intValue", "longValue", "shortValue", "byteValue"):
                return int(target)
            if mname in ("floatValue", "doubleValue"):
                return float(target)
            if mname == "booleanValue":
                return bool(target)
            if mname == "toString":
                return str(target)
            if mname == "equals":
                return target == coerced[0]

        if not is_static and isinstance(target, list) and not isinstance(target, JavaObject):
            if mname == "size":
                return len(target)
            if mname == "isEmpty":
                return len(target) == 0
            if mname == "add":
                if len(coerced) == 2:
                    target.insert(int(coerced[0]), coerced[1])
                    return None
                target.append(coerced[0])
                return True
            if mname == "get":
                return target[int(coerced[0])]
            if mname == "set":
                i = int(coerced[0])
                old = target[i]
                target[i] = coerced[1]
                return old
            if mname == "clear":
                target.clear()
                return None
            if mname == "remove":
                if params == ("I",):
                    return target.pop(int(coerced[0]))
                try:
                    target.remove(coerced[0])
                    return True
                except ValueError:
                    return False
            if mname == "iterator":
                return tg_java._Iterator(list(target))
            if mname == "toArray":
                return list(target)

        if not is_static and mname == "iterator" and target is not None and not callable(getattr(target, "iterator", None)):
            if hasattr(target, "__iter__"):
                return tg_java._Iterator(list(target))

        if not is_static and isinstance(target, dict):
            if mname == "size":
                return len(target)
            if mname == "isEmpty":
                return len(target) == 0
            if mname == "get":
                return target.get(coerced[0])
            if mname == "put":
                old = target.get(coerced[0])
                target[coerced[0]] = coerced[1]
                return old
            if mname == "containsKey":
                return coerced[0] in target
            if mname == "remove":
                return target.pop(coerced[0], None)
            if mname == "clear":
                target.clear()
                return None
            if mname == "values":
                return tg_java.ArrayList(list(target.values()))
            if mname == "keySet":
                return tg_java.ArrayList(list(target.keys()))
            if mname == "entrySet":
                return tg_java.ArrayList([tg_java._Entry(k, v) for k, v in target.items()])

        if jowner == "java.lang.Class":
            if is_static and mname == "forName":
                cname = str(coerced[0])
                if len(coerced) >= 3 and coerced[2] is not None and hasattr(coerced[2], "loadClass"):
                    loaded = coerced[2].loadClass(cname)
                    if isinstance(loaded, tg_java.JavaClassInfo):
                        return loaded
                    if isinstance(loaded, type):
                        return tg_java.JavaClassInfo(getattr(loaded, "_java_name", cname), loaded)
                return tg_java.Class.forName(cname)
            if not is_static and mname in ("getDeclaredMethod", "getMethod"):
                method_name = str(coerced[0])
                ptypes = coerced[1] if len(coerced) > 1 and isinstance(coerced[1], (list, tuple)) else coerced[1:]
                return getattr(target, mname)(method_name, *(ptypes or ()))
            if not is_static and mname == "getClassLoader":
                if getattr(target, "_dex_loader", None) is not None:
                    return target._dex_loader
                return self.loader

        if jowner == "java.lang.reflect.Method" and mname == "invoke":
            recv = coerced[0]
            margs = coerced[1] if len(coerced) > 1 else ()
            if margs is None:
                margs = ()
            elif not isinstance(margs, (list, tuple)):
                margs = (margs,)
            return target.invoke(recv, *margs)

        if jowner == "java.lang.StringBuilder" and mname == "append":
            val = coerced[0]
            if params == ("C",) and isinstance(val, int):
                val = chr(val & 0xFFFF)
            elif params == ("Z",):
                val = "true" if val else "false"
            return target.append(val)

        if jowner == "java.lang.Object" and mname == "getClass":
            if hasattr(target, "getClass") and callable(target.getClass):
                return target.getClass()
            return tg_java.JavaClassInfo(getattr(type(target), "_java_name", type(target).__name__), type(target))

        if jowner == "java.lang.Math":
            if mname == "hypot":
                return math.hypot(float(coerced[0]), float(coerced[1]))
            if mname == "toDegrees":
                return math.degrees(float(coerced[0]))
            if mname == "signum":
                v = float(coerced[0])
                return 1.0 if v > 0 else (-1.0 if v < 0 else 0.0)
            if mname == "exp":
                return math.exp(float(coerced[0]))
            if mname == "pow":
                return math.pow(float(coerced[0]), float(coerced[1]))

        if jowner == "java.lang.Float" and mname == "isNaN":
            return math.isnan(float(coerced[0]))

        if jowner == "java.lang.Character":
            cp = int(coerced[0]) if coerced else 0
            if mname == "charCount":
                return 2 if cp >= 0x10000 else 1
            if mname == "codePointAt":
                s, idx = str(coerced[0]), int(coerced[1])
                return ord(s[idx]) if 0 <= idx < len(s) else 0
            if mname == "isLowSurrogate":
                return 0xDC00 <= cp <= 0xDFFF
            if mname in ("isSpaceChar", "isWhitespace"):
                return chr(cp).isspace()

        if is_static:
            cls = self.get_class(owner_desc, init=False)
            fn = getattr(cls, mname, None)
            if callable(fn):
                return fn(*coerced)
            return None

        if target is None:
            raise tg_java.lookup("java.lang.NullPointerException")(
                "null receiver calling %s->%s" % (jowner, mname))
        fn = getattr(target, mname, None)
        if callable(fn):
            return fn(*coerced)
        return None

    def invoke_dex(self, method, this_obj, args):
        if method is None or method.code is None:
            return _default_val(method.ret) if method is not None else None
        code = method.code
        regs = [0] * code.regs
        slot = code.regs - code.ins
        if not method.is_static:
            regs[slot] = this_obj
            slot += 1
        for ptype, val in zip(method.params, args):
            if slot < code.regs:
                regs[slot] = val
            slot += 2 if ptype in _WIDE else 1
        return self._exec(method, code, regs)

    def _find_catch(self, code, pc, exc):
        for start, end, handlers, catch_all in code.tries:
            if start <= pc < end:
                exc_jname = getattr(type(exc), "_java_name", type(exc).__name__)
                for h_desc, addr in handlers:
                    h_jname = _desc_to_java(h_desc)
                    if h_jname in ("java.lang.Throwable", "java.lang.Exception", "java.lang.Object") or h_jname == exc_jname:
                        return addr
                    h_cls = self.get_class(h_desc, init=False)
                    if isinstance(h_cls, type) and isinstance(exc, h_cls):
                        return addr
                if catch_all is not None:
                    return catch_all
        return None

    def _exec(self, method, code, regs):
        dex = self.dex
        units = code.units
        size = len(units)
        pc = 0
        last_result = None
        last_exc = None
        locks = []

        while 0 <= pc < size:
            cur_pc = pc
            try:
                w0 = units[pc]
                op = w0 & 0xFF
                if op == 0x00:
                    if w0 == 0x0100:
                        pc += units[pc + 1] * 2 + 4
                    elif w0 == 0x0200:
                        pc += units[pc + 1] * 4 + 2
                    elif w0 == 0x0300:
                        w = units[pc + 1]
                        cnt = units[pc + 2] | (units[pc + 3] << 16)
                        pc += (cnt * w + 1) // 2 + 4
                    else:
                        pc += 1
                    continue

                a4 = (w0 >> 8) & 0xF
                b4 = w0 >> 12
                aa = w0 >> 8

                if op in (0x01, 0x04, 0x07):
                    regs[a4] = regs[b4]
                    pc += 1
                elif op in (0x02, 0x05, 0x08):
                    regs[aa] = regs[units[pc + 1]]
                    pc += 2
                elif op in (0x03, 0x06, 0x09):
                    regs[units[pc + 1]] = regs[units[pc + 2]]
                    pc += 3
                elif op in (0x0A, 0x0B, 0x0C):
                    regs[aa] = last_result
                    pc += 1
                elif op == 0x0D:
                    regs[aa] = last_exc
                    pc += 1
                elif op == 0x0E:
                    return None
                elif op in (0x0F, 0x10):
                    return _coerce_arg(regs[aa], method.ret)
                elif op == 0x11:
                    v = regs[aa]
                    return None if (type(v) is int and v == 0) else v
                elif op == 0x12:
                    regs[a4] = _s(b4, 4)
                    pc += 1
                elif op in (0x13, 0x16):
                    regs[aa] = _s(units[pc + 1], 16)
                    pc += 2
                elif op in (0x14, 0x17):
                    regs[aa] = _s(units[pc + 1] | (units[pc + 2] << 16), 32)
                    pc += 3
                elif op == 0x15:
                    regs[aa] = _s(units[pc + 1] << 16, 32)
                    pc += 2
                elif op == 0x18:
                    v = units[pc + 1] | (units[pc + 2] << 16) | (units[pc + 3] << 32) | (units[pc + 4] << 48)
                    regs[aa] = _s(v, 64)
                    pc += 5
                elif op == 0x19:
                    regs[aa] = _s(units[pc + 1] << 48, 64)
                    pc += 2
                elif op == 0x1A:
                    s = dex.strings[units[pc + 1]]
                    regs[aa] = tg_java.run_string_constant_hooks(s)
                    pc += 2
                elif op == 0x1B:
                    s = dex.strings[units[pc + 1] | (units[pc + 2] << 16)]
                    regs[aa] = tg_java.run_string_constant_hooks(s)
                    pc += 3
                elif op == 0x1C:
                    regs[aa] = self.get_class_info(dex.types[units[pc + 1]])
                    pc += 2
                elif op == 0x1D:
                    obj = regs[aa]
                    if obj is not None:
                        lk = _monitor(obj)
                        lk.acquire()
                        locks.append(lk)
                    pc += 1
                elif op == 0x1E:
                    obj = regs[aa]
                    if obj is not None:
                        lk = _monitor(obj)
                        try:
                            lk.release()
                            if lk in locks:
                                locks.remove(lk)
                        except RuntimeError:
                            pass
                    pc += 1
                elif op == 0x1F:
                    if type(regs[aa]) is int and regs[aa] == 0:
                        regs[aa] = None
                    pc += 2
                elif op == 0x20:
                    obj = regs[b4]
                    tdesc = dex.types[units[pc + 1]]
                    if obj is None or (type(obj) is int and obj == 0):
                        regs[a4] = 0
                    else:
                        cls = self.get_class(tdesc, init=False)
                        if isinstance(cls, type):
                            regs[a4] = 1 if isinstance(obj, cls) else 0
                        else:
                            regs[a4] = 0
                    pc += 2
                elif op == 0x21:
                    arr = regs[b4]
                    regs[a4] = len(arr) if arr is not None else 0
                    pc += 1
                elif op == 0x22:
                    tdesc = dex.types[units[pc + 1]]
                    if tdesc in self.defs:
                        regs[aa] = self._allocate_dex(tdesc)
                    else:
                        regs[aa] = _PendingHostInstance(self.get_class(tdesc, init=False))
                    pc += 2
                elif op == 0x23:
                    tdesc = dex.types[units[pc + 1]]
                    elem = tdesc[1:] if tdesc.startswith("[") else "Ljava/lang/Object;"
                    n = max(0, _i32(regs[b4]))
                    regs[a4] = [_default_val(elem) for _ in range(n)]
                    pc += 2
                elif op in (0x24, 0x25):
                    if op == 0x24:
                        cnt = b4
                        w2 = units[pc + 2]
                        rlist = [w2 & 0xF, (w2 >> 4) & 0xF, (w2 >> 8) & 0xF, w2 >> 12, a4][:cnt]
                    else:
                        rlist = list(range(units[pc + 2], units[pc + 2] + aa))
                    last_result = [regs[r] for r in rlist]
                    pc += 3
                elif op == 0x26:
                    arr = regs[aa]
                    off = _s(units[pc + 1] | (units[pc + 2] << 16), 32)
                    p = pc + off
                    ewidth = units[p + 1]
                    ecount = units[p + 2] | (units[p + 3] << 16)
                    raw_u = units[p + 4:p + 4 + (ecount * ewidth + 1) // 2]
                    bdata = struct.pack("<%dH" % len(raw_u), *raw_u)
                    fmt = {1: "b", 2: "h", 4: "i", 8: "q"}.get(ewidth, "b")
                    for i in range(min(ecount, len(arr))):
                        arr[i] = struct.unpack_from("<" + fmt, bdata, i * ewidth)[0]
                    pc += 3
                elif op == 0x27:
                    exc = regs[aa]
                    if not isinstance(exc, BaseException):
                        exc = RuntimeError(str(exc))
                    raise exc
                elif op == 0x28:
                    pc += _s(aa, 8)
                elif op == 0x29:
                    pc += _s(units[pc + 1], 16)
                elif op == 0x2A:
                    pc += _s(units[pc + 1] | (units[pc + 2] << 16), 32)
                elif op == 0x2B:
                    val = _i32(regs[aa])
                    off = _s(units[pc + 1] | (units[pc + 2] << 16), 32)
                    p = pc + off
                    cnt = units[p + 1]
                    first_key = _s(units[p + 2] | (units[p + 3] << 16), 32)
                    idx = val - first_key
                    if 0 <= idx < cnt:
                        t_off = _s(units[p + 4 + idx * 2] | (units[p + 5 + idx * 2] << 16), 32)
                        pc += t_off
                    else:
                        pc += 3
                elif op == 0x2C:
                    val = _i32(regs[aa])
                    off = _s(units[pc + 1] | (units[pc + 2] << 16), 32)
                    p = pc + off
                    cnt = units[p + 1]
                    jumped = False
                    for i in range(cnt):
                        k = _s(units[p + 2 + i * 2] | (units[p + 3 + i * 2] << 16), 32)
                        if k == val:
                            t_off = _s(units[p + 2 + cnt * 2 + i * 2] | (units[p + 3 + cnt * 2 + i * 2] << 16), 32)
                            pc += t_off
                            jumped = True
                            break
                    if not jumped:
                        pc += 3
                elif 0x2D <= op <= 0x31:
                    w1 = units[pc + 1]
                    rb, rc = w1 & 0xFF, w1 >> 8
                    if op in (0x2D, 0x2E):
                        vb, vc = _f32(regs[rb]), _f32(regs[rc])
                        if math.isnan(vb) or math.isnan(vc):
                            regs[aa] = -1 if op == 0x2D else 1
                        else:
                            regs[aa] = (vb > vc) - (vb < vc)
                    elif op in (0x2F, 0x30):
                        vb, vc = _f64(regs[rb]), _f64(regs[rc])
                        if math.isnan(vb) or math.isnan(vc):
                            regs[aa] = -1 if op == 0x2F else 1
                        else:
                            regs[aa] = (vb > vc) - (vb < vc)
                    else:
                        vb, vc = _i64(regs[rb]), _i64(regs[rc])
                        regs[aa] = (vb > vc) - (vb < vc)
                    pc += 2
                elif 0x32 <= op <= 0x37:
                    va, vb = regs[a4], regs[b4]
                    if op == 0x32:
                        cond = (_is_zero(va) and _is_zero(vb)) if (va is None or vb is None) else (va is vb or va == vb)
                    elif op == 0x33:
                        cond = not ((_is_zero(va) and _is_zero(vb)) if (va is None or vb is None) else (va is vb or va == vb))
                    elif op == 0x34:
                        cond = _i32(va) < _i32(vb)
                    elif op == 0x35:
                        cond = _i32(va) >= _i32(vb)
                    elif op == 0x36:
                        cond = _i32(va) > _i32(vb)
                    else:
                        cond = _i32(va) <= _i32(vb)
                    pc += _s(units[pc + 1], 16) if cond else 2
                elif 0x38 <= op <= 0x3D:
                    va = regs[aa]
                    if op == 0x38:
                        cond = _is_zero(va)
                    elif op == 0x39:
                        cond = not _is_zero(va)
                    elif op == 0x3A:
                        cond = _i32(va) < 0
                    elif op == 0x3B:
                        cond = _i32(va) >= 0
                    elif op == 0x3C:
                        cond = _i32(va) > 0
                    else:
                        cond = _i32(va) <= 0
                    pc += _s(units[pc + 1], 16) if cond else 2
                elif 0x44 <= op <= 0x4A:
                    w1 = units[pc + 1]
                    arr, idx = regs[w1 & 0xFF], _i32(regs[w1 >> 8])
                    regs[aa] = arr[idx]
                    pc += 2
                elif 0x4B <= op <= 0x51:
                    w1 = units[pc + 1]
                    arr, idx = regs[w1 & 0xFF], _i32(regs[w1 >> 8])
                    val = regs[aa]
                    if op == 0x4D and type(val) is int and val == 0:
                        val = None
                    arr[idx] = val
                    pc += 2
                elif 0x52 <= op <= 0x58:
                    _fcls, fname, ftyp = dex.fields[units[pc + 1]]
                    obj = regs[b4]
                    if obj is None:
                        raise tg_java.lookup("java.lang.NullPointerException")("iget %s on null" % fname)
                    regs[a4] = getattr(obj, fname, _default_val(ftyp))
                    pc += 2
                elif 0x59 <= op <= 0x5F:
                    _fcls, fname, ftyp = dex.fields[units[pc + 1]]
                    obj = regs[b4]
                    if obj is None:
                        raise tg_java.lookup("java.lang.NullPointerException")("iput %s on null" % fname)
                    val = _coerce_arg(regs[a4], ftyp)
                    setattr(obj, fname, val)
                    pc += 2
                elif 0x60 <= op <= 0x66:
                    fcls, fname, ftyp = dex.fields[units[pc + 1]]
                    cls = self.get_class(fcls, init=True)
                    regs[aa] = getattr(cls, fname, _default_val(ftyp))
                    pc += 2
                elif 0x67 <= op <= 0x6D:
                    fcls, fname, ftyp = dex.fields[units[pc + 1]]
                    cls = self.get_class(fcls, init=True)
                    val = _coerce_arg(regs[aa], ftyp)
                    setattr(cls, fname, val)
                    pc += 2
                elif 0x6E <= op <= 0x78:
                    is_range = op >= 0x74
                    kind = (op - 0x74) if is_range else (op - 0x6E)
                    mcls, mname, (mparams, mret) = dex.methods[units[pc + 1]]
                    if is_range:
                        rlist = list(range(units[pc + 2], units[pc + 2] + aa))
                    else:
                        w2 = units[pc + 2]
                        rlist = [w2 & 0xF, (w2 >> 4) & 0xF, (w2 >> 8) & 0xF, w2 >> 12, a4][:b4]
                    is_static = (kind == 3)
                    pos_r = 0
                    recv = None
                    if not is_static:
                        recv = regs[rlist[0]] if rlist else None
                        pos_r = 1
                    call_args = []
                    for pdesc in mparams:
                        call_args.append(regs[rlist[pos_r]] if pos_r < len(rlist) else _default_val(pdesc))
                        pos_r += 2 if pdesc in _WIDE else 1

                    if is_static:
                        if mcls in self.defs:
                            self._ensure_clinit(mcls)
                            dm = self._resolve_method(mcls, mname, mparams, len(call_args), True)
                            last_result = self.invoke_dex(dm, None, call_args)
                        else:
                            last_result = self._call_host(mcls, mname, mparams, mret, None, call_args, True)
                    else:
                        if isinstance(recv, _PendingHostInstance) and mname == "<init>":
                            real_obj = self._call_host(mcls, mname, mparams, mret, recv, call_args, False)
                            for ri in range(len(regs)):
                                if regs[ri] is recv:
                                    regs[ri] = real_obj
                            last_result = None
                        else:
                            recv_def = getattr(type(recv), "_dex_def", None)
                            target_desc = None
                            if kind == 1:
                                my_def = self.defs.get(method.owner_desc)
                                if my_def and my_def.super_desc in self.defs:
                                    target_desc = my_def.super_desc
                            elif kind == 2:
                                if mcls in self.defs:
                                    target_desc = mcls
                            else:
                                if recv_def is not None:
                                    target_desc = recv_def.desc
                                elif mcls in self.defs:
                                    target_desc = mcls

                            dm = None
                            if target_desc is not None:
                                dm = self._resolve_method(
                                    target_desc, mname, mparams, len(call_args), False, direct=(kind == 2))
                            if dm is not None:
                                last_result = self.invoke_dex(dm, recv, call_args)
                            else:
                                last_result = self._call_host(mcls, mname, mparams, mret, recv, call_args, False)
                    pc += 3
                elif 0x7B <= op <= 0x8F:
                    vb = regs[b4]
                    if op == 0x7B:
                        regs[a4] = _i32(-_i32(vb))
                    elif op == 0x7C:
                        regs[a4] = _i32(~_i32(vb))
                    elif op == 0x7D:
                        regs[a4] = _i64(-_i64(vb))
                    elif op == 0x7E:
                        regs[a4] = _i64(~_i64(vb))
                    elif op == 0x7F:
                        regs[a4] = -_f32(vb)
                    elif op == 0x80:
                        regs[a4] = -_f64(vb)
                    elif op == 0x81:
                        regs[a4] = _i64(_i32(vb))
                    elif op == 0x82:
                        regs[a4] = float(_i32(vb))
                    elif op == 0x83:
                        regs[a4] = float(_i32(vb))
                    elif op == 0x84:
                        regs[a4] = _i32(_i64(vb))
                    elif op == 0x85:
                        regs[a4] = float(_i64(vb))
                    elif op == 0x86:
                        regs[a4] = float(_i64(vb))
                    elif op == 0x87:
                        f = _f32(vb)
                        regs[a4] = 0 if math.isnan(f) else max(-2147483648, min(2147483647, int(f)))
                    elif op == 0x88:
                        f = _f32(vb)
                        regs[a4] = 0 if math.isnan(f) else int(f)
                    elif op == 0x89:
                        regs[a4] = float(_f32(vb))
                    elif op == 0x8A:
                        f = _f64(vb)
                        regs[a4] = 0 if math.isnan(f) else max(-2147483648, min(2147483647, int(f)))
                    elif op == 0x8B:
                        f = _f64(vb)
                        regs[a4] = 0 if math.isnan(f) else int(f)
                    elif op == 0x8C:
                        regs[a4] = float(_f64(vb))
                    elif op == 0x8D:
                        regs[a4] = ((_i32(vb) + 128) & 0xFF) - 128
                    elif op == 0x8E:
                        regs[a4] = _i32(vb) & 0xFFFF
                    elif op == 0x8F:
                        regs[a4] = ((_i32(vb) + 32768) & 0xFFFF) - 32768
                    pc += 1
                elif 0x90 <= op <= 0xCF:
                    if op < 0xB0:
                        w1 = units[pc + 1]
                        dst, va, vb = aa, regs[w1 & 0xFF], regs[w1 >> 8]
                        idx = op - 0x90
                        step = 2
                    else:
                        dst, va, vb = a4, regs[a4], regs[b4]
                        idx = op - 0xB0
                        step = 1
                    if idx < 11:
                        ia, ib = _i32(va), _i32(vb)
                        if idx == 0:
                            regs[dst] = _i32(ia + ib)
                        elif idx == 1:
                            regs[dst] = _i32(ia - ib)
                        elif idx == 2:
                            regs[dst] = _i32(ia * ib)
                        elif idx == 3:
                            regs[dst] = _i32(_div_trunc(ia, ib))
                        elif idx == 4:
                            regs[dst] = _i32(_rem_trunc(ia, ib))
                        elif idx == 5:
                            regs[dst] = _i32(ia & ib)
                        elif idx == 6:
                            regs[dst] = _i32(ia | ib)
                        elif idx == 7:
                            regs[dst] = _i32(ia ^ ib)
                        elif idx == 8:
                            regs[dst] = _i32(ia << (ib & 31))
                        elif idx == 9:
                            regs[dst] = _i32(ia >> (ib & 31))
                        else:
                            regs[dst] = _i32(_u32(ia) >> (ib & 31))
                    elif idx < 22:
                        la, lb = _i64(va), _i64(vb)
                        sub = idx - 11
                        if sub == 0:
                            regs[dst] = _i64(la + lb)
                        elif sub == 1:
                            regs[dst] = _i64(la - lb)
                        elif sub == 2:
                            regs[dst] = _i64(la * lb)
                        elif sub == 3:
                            regs[dst] = _i64(_div_trunc(la, lb))
                        elif sub == 4:
                            regs[dst] = _i64(_rem_trunc(la, lb))
                        elif sub == 5:
                            regs[dst] = _i64(la & lb)
                        elif sub == 6:
                            regs[dst] = _i64(la | lb)
                        elif sub == 7:
                            regs[dst] = _i64(la ^ lb)
                        elif sub == 8:
                            regs[dst] = _i64(la << (lb & 63))
                        elif sub == 9:
                            regs[dst] = _i64(la >> (lb & 63))
                        else:
                            regs[dst] = _i64(_u64(la) >> (lb & 63))
                    elif idx < 27:
                        fa, fb = _f32(va), _f32(vb)
                        sub = idx - 22
                        if sub == 0:
                            regs[dst] = fa + fb
                        elif sub == 1:
                            regs[dst] = fa - fb
                        elif sub == 2:
                            regs[dst] = fa * fb
                        elif sub == 3:
                            regs[dst] = fa / fb if fb != 0.0 else float("inf")
                        else:
                            regs[dst] = math.fmod(fa, fb)
                    else:
                        da, db = _f64(va), _f64(vb)
                        sub = idx - 27
                        if sub == 0:
                            regs[dst] = da + db
                        elif sub == 1:
                            regs[dst] = da - db
                        elif sub == 2:
                            regs[dst] = da * db
                        elif sub == 3:
                            regs[dst] = da / db if db != 0.0 else float("inf")
                        else:
                            regs[dst] = math.fmod(da, db)
                    pc += step
                elif 0xD0 <= op <= 0xE2:
                    if op <= 0xD7:
                        dst, va, lit = a4, _i32(regs[b4]), _s(units[pc + 1], 16)
                        sub = op - 0xD0
                    else:
                        w1 = units[pc + 1]
                        dst, va, lit = aa, _i32(regs[w1 & 0xFF]), _s(w1 >> 8, 8)
                        sub = op - 0xD8
                    if sub == 0:
                        regs[dst] = _i32(va + lit)
                    elif sub == 1:
                        regs[dst] = _i32(lit - va)
                    elif sub == 2:
                        regs[dst] = _i32(va * lit)
                    elif sub == 3:
                        regs[dst] = _i32(_div_trunc(va, lit))
                    elif sub == 4:
                        regs[dst] = _i32(_rem_trunc(va, lit))
                    elif sub == 5:
                        regs[dst] = _i32(va & lit)
                    elif sub == 6:
                        regs[dst] = _i32(va | lit)
                    elif sub == 7:
                        regs[dst] = _i32(va ^ lit)
                    elif sub == 8:
                        regs[dst] = _i32(va << (lit & 31))
                    elif sub == 9:
                        regs[dst] = _i32(va >> (lit & 31))
                    else:
                        regs[dst] = _i32(_u32(va) >> (lit & 31))
                    pc += 2
                else:
                    info = tg_dex._OPS.get(op)
                    pc += tg_dex._SIZES[info[1]] if info else 1
            except Exception as exc:
                handler_pc = self._find_catch(code, cur_pc, exc)
                if handler_pc is not None:
                    last_exc = exc
                    pc = handler_pc
                    continue
                for lk in reversed(locks):
                    try:
                        lk.release()
                    except RuntimeError:
                        pass
                raise
        return _default_val(method.ret)


def _extract_dex_bytes(source):
    if isinstance(source, (bytes, bytearray, memoryview)):
        return bytes(source)
    if isinstance(source, (list, tuple)) and source:
        return _extract_dex_bytes(source[0])
    arr = getattr(source, "array", None)
    if callable(arr):
        return bytes(arr())
    data = getattr(source, "_data", None)
    if isinstance(data, (bytes, bytearray)):
        return bytes(data)
    return b""


class _BaseDexClassLoader(JavaObject):
    def __init__(self, raw_bytes=b"", parent=None):
        self._parent = parent
        self._vm = DexVM(raw_bytes, loader=self) if raw_bytes[:4] == b"dex\n" else None

    def getParent(self):
        return self._parent

    def findClass(self, name):
        return self.loadClass(name)

    def loadClass(self, name, resolve=False):
        name = str(name)
        if self._vm is not None:
            desc = _java_to_desc(name)
            if desc in self._vm.defs:
                return self._vm.get_class(desc, init=True)
        if self._parent is not None and hasattr(self._parent, "loadClass"):
            try:
                found = self._parent.loadClass(name)
                if found is not None:
                    return found
            except Exception:
                pass
        return tg_java.ensure_class(name)


class InMemoryDexClassLoader(_BaseDexClassLoader):
    _java_name = "dalvik.system.InMemoryDexClassLoader"

    def __init__(self, dex_buffer, parent=None, *args):
        raw = _extract_dex_bytes(dex_buffer)
        super().__init__(raw, parent)


class DexClassLoader(_BaseDexClassLoader):
    _java_name = "dalvik.system.DexClassLoader"

    def __init__(self, dex_path, optimized_dir=None, library_path=None, parent=None, *args):
        raw = b""
        path = str(dex_path or "")
        if path and os.path.isfile(path):
            with open(path, "rb") as f:
                data = f.read()
            if data[:4] == b"dex\n":
                raw = data
            elif data[:2] == b"PK":
                with zipfile.ZipFile(io.BytesIO(data)) as zf:
                    for item in zf.namelist():
                        if item.endswith(".dex"):
                            raw = zf.read(item)
                            break
        super().__init__(raw, parent)


def install(shims):
    shims.setdefault("dalvik.system", {}).update({
        "InMemoryDexClassLoader": InMemoryDexClassLoader,
        "DexClassLoader": DexClassLoader,
    })
    tg_java._register(InMemoryDexClassLoader, DexClassLoader)

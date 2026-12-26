import json
import threading

import _compat
import _extera



_ids = [0]
_bitmaps = [0]
_lock = threading.RLock()
_views = {}
_sheets = {}
_metrics = None
_metrics_lock = threading.Lock()


def _nid():
    with _lock:
        _ids[0] += 1
        return _ids[0]


def _native(name):
    return getattr(_extera, name, None)


def _send_update(op):
    native = _native("views_update")
    if native is None:
        return
    try:
        native(json.dumps(op, ensure_ascii=False))
    except Exception:
        pass


def _metrics_data():
    global _metrics
    with _metrics_lock:
        if _metrics is None:
            native = _native("ui_metrics")
            if native is None:
                _metrics = {"dp": 2.0, "width": 1080, "height": 1920}
            else:
                try:
                    _metrics = json.loads(native())
                except Exception:
                    _metrics = {"dp": 2.0, "width": 1080, "height": 1920}
        return _metrics


class _DisplaySize:
    @property
    def x(self):
        return int(_metrics_data().get("width", 1080))

    @property
    def y(self):
        return int(_metrics_data().get("height", 1920))


displaySize = _DisplaySize()


def dp(value):
    try:
        return int(round(float(value) * float(_metrics_data().get("dp", 2.0))))
    except Exception:
        return int(value)


def density():
    try:
        return float(_metrics_data().get("dp", 2.0))
    except Exception:
        return 2.0


def theme_color(name):
    native = _native("theme_color")
    if native is None:
        return 0
    try:
        return int(native(str(name)))
    except Exception:
        return 0


_owners = {}


def _scope(view_id):
    import extera_host
    return extera_host.owner_scope(_owners.get(view_id))


def _accepts(fn, count):
    import inspect
    try:
        params = list(inspect.signature(fn).parameters.values())
    except (TypeError, ValueError):
        return True
    if any(p.kind == p.VAR_POSITIONAL for p in params):
        return True
    required = [p for p in params if p.default is p.empty and p.kind in (p.POSITIONAL_ONLY, p.POSITIONAL_OR_KEYWORD)]
    return len(required) <= count <= len(params)


def call_listener(listener, method, *args):
    from android_utils import safe_call
    if listener is None:
        return None
    fn = getattr(listener, method, None)
    if not callable(fn):
        fn = listener if callable(listener) else None
    if fn is None:
        return None
    for count in range(len(args), -1, -1):
        if _accepts(fn, count):
            return safe_call(fn, *args[:count])
    return safe_call(fn)


def _fire_click(view):
    call_listener(view._click, "onClick", view)


def dispatch_click(view_id):
    with _lock:
        view = _views.get(view_id)
    if view is None:
        return False
    with _scope(view_id):
        _fire_click(view)
    return True


def dispatch_text_changed(view_id, text):
    with _lock:
        view = _views.get(view_id)
    if view is None:
        return False
    from android_utils import safe_call
    previous = str(view._props.get("text") or "")
    text = str(text)
    view._props["text"] = text
    with _scope(view_id):
        for watcher in getattr(view, "_watchers", []):
            safe_call(getattr(watcher, "beforeTextChanged", None), previous, 0, len(previous), len(text))
            safe_call(getattr(watcher, "onTextChanged", None), text, 0, len(previous), len(text))
            safe_call(getattr(watcher, "afterTextChanged", None), text)
    return True


def dispatch_checked(view_id, checked):
    with _lock:
        view = _views.get(view_id)
    if view is None:
        return False
    from android_utils import safe_call
    view._props["checked"] = bool(checked)
    listener = getattr(view, "_checked_listener", None)
    with _scope(view_id):
        safe_call(getattr(listener, "onCheckedChanged", listener), view, bool(checked))
        _fire_click(view)
    return True


def dispatch_progress(view_id, progress, phase="change"):
    with _lock:
        view = _views.get(view_id)
    if view is None:
        return False
    from android_utils import safe_call
    view._props["progress"] = int(progress)
    listener = getattr(view, "_seek_listener", None)
    if listener is None:
        return True
    with _scope(view_id):
        if phase == "start":
            safe_call(getattr(listener, "onStartTrackingTouch", None), view)
        elif phase == "stop":
            safe_call(getattr(listener, "onStopTrackingTouch", None), view)
        else:
            safe_call(getattr(listener, "onProgressChanged", None), view, int(progress), True)
    return True


def handle_sheet_closed(sheet_id):
    entry = _sheets.pop(sheet_id, None)
    if entry and entry.get("overlay") is not None:
        _overlays.pop(entry["overlay"], None)
    if entry and entry.get("dismiss") is not None:
        call_listener(entry["dismiss"], "onDismiss", entry.get("owner"))
    with _lock:
        for view in list(_views.values()):
            if view._sheet == sheet_id:
                view._sheet = None
                view._live = False
    return True



class GradientDrawable:
    RECTANGLE = 0
    OVAL = 1
    LINE = 2
    RING = 3
    LINEAR_GRADIENT = 0
    RADIAL_GRADIENT = 1
    SWEEP_GRADIENT = 2

    class Orientation:
        TOP_BOTTOM = "TOP_BOTTOM"
        TR_BL = "TR_BL"
        RIGHT_LEFT = "RIGHT_LEFT"
        BR_TL = "BR_TL"
        BOTTOM_TOP = "BOTTOM_TOP"
        BL_TR = "BL_TR"
        LEFT_RIGHT = "LEFT_RIGHT"
        TL_BR = "TL_BR"

    def __init__(self, orientation=None, colors=None):
        self.kind = "rounded"
        self.radius = 0
        self.color = None
        self.gradient = list(colors) if colors else None
        self.orientation = orientation
        self.stroke = None

    def setCornerRadius(self, radius):
        self.radius = float(radius)
        return self

    def setCornerRadii(self, radii):
        try:
            vals = [float(v) for v in radii]
            if vals:
                self.radius = max(vals)
        except Exception:
            pass
        return self

    def setShape(self, shape):
        self.shape = shape
        return self

    def __getattr__(self, item):
        if item.startswith(("set", "mutate", "invalidate")):
            return lambda *args, **kwargs: self
        raise AttributeError(item)

    def setColor(self, color):
        self.color = int(color) if color is not None else None
        return self

    def setColors(self, colors):
        self.gradient = list(colors) if colors else None
        return self

    def setOrientation(self, orientation):
        self.orientation = orientation
        return self

    def setStroke(self, width, color):
        self.stroke = [float(width), int(color)]
        return self

    def _data(self):
        data = {"kind": "rounded", "radius": self.radius}
        if self.color is not None:
            data["color"] = self.color
        if self.gradient:
            data["gradient"] = [int(c) for c in self.gradient]
        if self.stroke:
            data["stroke"] = self.stroke
        return data


class Drawable:
    def mutate(self):
        return self

    def setBounds(self, *args):
        if len(args) == 4:
            self._bounds = (int(args[0]), int(args[1]), int(args[2]), int(args[3]))
        elif len(args) == 1 and hasattr(args[0], "left"):
            r = args[0]
            self._bounds = (int(r.left), int(r.top), int(r.right), int(r.bottom))
        return self

    def getBounds(self):
        b = getattr(self, "_bounds", (0, 0, 0, 0))
        return RectF(b[0], b[1], b[2], b[3])

    def setAlpha(self, alpha):
        self._alpha = int(alpha)
        return self

    def getAlpha(self):
        return getattr(self, "_alpha", 255)

    def setColorFilter(self, *args):
        return self

    def clearColorFilter(self):
        return self

    def setTint(self, color):
        self._tint = int(color)
        return self

    def setTintList(self, tint):
        return self

    def setTintMode(self, mode):
        return self

    def setCallback(self, cb):
        return self

    def invalidateSelf(self):
        return self

    def getIntrinsicWidth(self):
        return getattr(self, "width", -1)

    def getIntrinsicHeight(self):
        return getattr(self, "height", -1)

    def setVisible(self, visible, restart=False):
        return True

    def isVisible(self):
        return True

    def getOpacity(self):
        return -3

    def draw(self, canvas):
        return None

    def __getattr__(self, item):
        if item.startswith(("set", "mutate", "invalidate", "clear", "copy")):
            return lambda *args, **kwargs: self
        raise AttributeError(item)


class ColorDrawable(Drawable):
    def __init__(self, color=0):
        self.color = int(color)

    def setColor(self, color):
        self.color = int(color)
        return self

    def getColor(self):
        return self.color

    def _data(self):
        return {"kind": "flat", "color": self.color}


class BitmapDrawable(Drawable):
    def __init__(self, resources=None, bitmap=None):
        self.bitmap = bitmap
        self.width = bitmap.width if bitmap is not None else -1
        self.height = bitmap.height if bitmap is not None else -1

    def getBitmap(self):
        return self.bitmap

    def _data(self):
        if self.bitmap is not None:
            self.bitmap._render()
            return {"kind": "bitmap", "bitmap": self.bitmap._id}
        return {"kind": "flat", "color": 0}


class LayerDrawable(Drawable):
    def __init__(self, layers=None):
        self.layers = list(layers or [])

    def setLayerInset(self, index, left, top, right, bottom):
        return self

    def _data(self):
        base = self.layers[0]._data() if self.layers else {"kind": "flat", "color": 0}
        return base



class Typeface(metaclass=_compat.LenientMeta):
    NORMAL = 0
    BOLD = 1
    ITALIC = 2
    BOLD_ITALIC = 3
    DEFAULT = 0
    DEFAULT_BOLD = 1
    MONOSPACE = 2
    SANS_SERIF = 3
    SERIF = 4


class RectF:
    def __init__(self, left=0, top=0, right=0, bottom=0):
        if isinstance(left, RectF):
            left, top, right, bottom = left.left, left.top, left.right, left.bottom
        self.left = float(left)
        self.top = float(top)
        self.right = float(right)
        self.bottom = float(bottom)

    def set(self, left=0.0, top=0.0, right=0.0, bottom=0.0):
        if hasattr(left, "left") and hasattr(left, "right"):
            self.left = float(left.left)
            self.top = float(left.top)
            self.right = float(left.right)
            self.bottom = float(left.bottom)
            return
        self.left = float(left)
        self.top = float(top)
        self.right = float(right)
        self.bottom = float(bottom)

    def width(self):
        return self.right - self.left

    def height(self):
        return self.bottom - self.top

    def centerX(self):
        return (self.left + self.right) * 0.5

    def centerY(self):
        return (self.top + self.bottom) * 0.5


class Paint(metaclass=_compat.LenientMeta):
    ANTI_ALIAS_FLAG = 1
    FILTER_BITMAP_FLAG = 2
    DITHER_FLAG = 4

    def __getattr__(self, item):
        if item.startswith("__"):
            raise AttributeError(item)
        return lambda *args, **kwargs: self

    class Style:
        FILL = 0
        STROKE = 1
        FILL_AND_STROKE = 2

    class Cap:
        BUTT = 0
        ROUND = 1
        SQUARE = 2

    class Join:
        MITER = 0
        ROUND = 1
        BEVEL = 2

    class Align:
        LEFT = 0
        CENTER = 1
        RIGHT = 2

    def __init__(self, flags=0):
        self.style = Paint.Style.FILL
        self.color = 0xFF000000
        self.alpha = 255
        self.stroke_width = 1.0
        self.stroke_cap = Paint.Cap.BUTT
        self.stroke_join = Paint.Join.MITER
        self.text_size = 16.0
        self.text_align = Paint.Align.LEFT
        self.typeface = Typeface.DEFAULT
        self.shader = None
        self.color_filter = None

    def setStyle(self, style):
        self.style = int(style)
        return self

    def setColor(self, color):
        c = int(color) & 0xFFFFFFFF
        self.color = c
        self.alpha = (c >> 24) & 0xFF
        return self

    def setARGB(self, a, r, g, b):
        a = max(0, min(255, int(a)))
        r = max(0, min(255, int(r)))
        g = max(0, min(255, int(g)))
        b = max(0, min(255, int(b)))
        self.alpha = a
        self.color = (a << 24) | (r << 16) | (g << 8) | b
        return self

    def setAlpha(self, alpha):
        self.alpha = max(0, min(255, int(alpha)))
        self.color = (self.alpha << 24) | (self.color & 0xFFFFFF)
        return self

    def getAlpha(self):
        return self.alpha

    def setStrokeWidth(self, width):
        self.stroke_width = float(width)
        return self

    def setStrokeCap(self, cap):
        self.stroke_cap = int(cap)
        return self

    def setStrokeJoin(self, join):
        self.stroke_join = int(join)
        return self

    def setShader(self, shader):
        self.shader = shader
        return shader

    def getShader(self):
        return self.shader

    def setColorFilter(self, color_filter):
        self.color_filter = color_filter
        return color_filter

    def getColorFilter(self):
        return self.color_filter

    def setTextSize(self, size):
        self.text_size = float(size)
        return self

    def setTextAlign(self, align):
        self.text_align = align
        return self

    def setTypeface(self, typeface):
        self.typeface = typeface if typeface is not None else Typeface.DEFAULT
        return self

    def measureText(self, text):
        native = _native("measure_text")
        if native is None:
            return float(len(str(text)) * self.text_size * 0.55)
        try:
            return float(native(str(text), int(self.text_size),
                                int(self.typeface) == Typeface.DEFAULT_BOLD))
        except Exception:
            return float(len(str(text)) * self.text_size * 0.55)

    def _data(self):
        data = {
            "style": int(self.style),
            "color": int(self.color),
            "alpha": int(self.alpha),
            "stroke_width": self.stroke_width,
            "stroke_cap": int(self.stroke_cap),
            "stroke_join": int(self.stroke_join),
            "text_size": self.text_size,
            "text_align": int(self.text_align),
            "bold": int(self.typeface) == Typeface.DEFAULT_BOLD,
        }
        if self.shader is not None and hasattr(self.shader, "_shader_data"):
            sd = self.shader._shader_data()
            if sd:
                data["shader"] = sd
        if self.color_filter is not None and hasattr(self.color_filter, "_cf_data"):
            cfd = self.color_filter._cf_data()
            if cfd:
                data["color_filter"] = cfd
        return data


class Bitmap:
    class Config:
        ARGB_8888 = 0
        RGB_565 = 1
        ALPHA_8 = 2

    def __init__(self, width, height, config=None):
        self._id = None
        self.width = max(1, int(width))
        self.height = max(1, int(height))
        self.ops = []
        self._rendered = False
        self._has_pixels = False
        self._recycled = False
        self._config = Bitmap.Config.ARGB_8888 if config is None else config
        self._mutable = True

    def getWidth(self):
        return self.width

    def getHeight(self):
        return self.height

    def getConfig(self):
        return self._config

    def isMutable(self):
        return self._mutable

    def isRecycled(self):
        return self._recycled

    def copy(self, config=None, is_mutable=True):
        self._render()
        bmp = Bitmap(self.width, self.height, config if config is not None else self._config)
        bmp._mutable = bool(is_mutable)
        with _lock:
            _bitmaps[0] += 1
            bmp._id = _bitmaps[0]
        bmp._rendered = True
        bmp._has_pixels = True
        native = _native("views_copy_bitmap")
        if native is not None and self._id is not None:
            try:
                native(self._id, bmp._id)
            except Exception:
                pass
        return bmp

    def getPixel(self, x, y):
        if self._recycled:
            return 0
        self._render()
        if self._id is None:
            return 0
        native = _native("views_bitmap_pixel")
        if native is None:
            return 0
        try:
            val = int(native(self._id, int(x), int(y)))
            return val - 0x100000000 if val >= 0x80000000 else val
        except Exception:
            return 0

    @staticmethod
    def _from_native(native_id, width, height):
        bmp = Bitmap(width, height, Bitmap.Config.ARGB_8888)
        bmp._id = int(native_id)
        bmp._rendered = True
        bmp._has_pixels = True
        return bmp

    def recycle(self):
        if self._recycled:
            return
        self._recycled = True
        self.ops.clear()
        if self._id is not None:
            native = _native("views_free_bitmap")
            if native is not None:
                try:
                    native(self._id)
                except Exception:
                    pass

    @staticmethod
    def createBitmap(*args):
        if len(args) >= 2 and isinstance(args[0], (int, float)):
            return Bitmap(int(args[0]), int(args[1]), args[2] if len(args) > 2 else None)
        if len(args) >= 5 and isinstance(args[0], Bitmap):
            return Bitmap(int(args[3]), int(args[4]))
        return Bitmap(1, 1)

    @staticmethod
    def createScaledBitmap(src, dst_width, dst_height, filter_flag=True):
        w = max(1, int(dst_width))
        h = max(1, int(dst_height))
        bmp = Bitmap(w, h)
        if isinstance(src, Bitmap):
            src._render()
            with _lock:
                _bitmaps[0] += 1
                bmp._id = _bitmaps[0]
            bmp._rendered = True
            bmp._has_pixels = True
            native = _native("views_scale_bitmap")
            if native is not None and src._id is not None:
                try:
                    native(src._id, bmp._id, w, h)
                except Exception:
                    pass
        return bmp

    def _render(self):
        if self._rendered or self._recycled:
            return
        self._rendered = True
        if self._id is None:
            with _lock:
                _bitmaps[0] += 1
                self._id = _bitmaps[0]
        if self._has_pixels:
            if not self.ops:
                return
            native = _native("views_draw_bitmap_ops") or _native("views_render_canvas")
        else:
            native = _native("views_render_canvas")
        if native is None:
            return
        try:
            native(self._id, self.width, self.height,
                   json.dumps(self.ops, ensure_ascii=False, separators=(",", ":")))
            self._has_pixels = True
            self.ops.clear()
        except Exception:
            pass


class Canvas:
    def __init__(self, bitmap=None, width=0, height=0):
        self._bitmap = bitmap
        self._width = int(width or 0)
        self._height = int(height or 0)
        self._ops = bitmap.ops if bitmap is not None else []
        self._save_count = 0

    def _append(self, data):
        if self._bitmap is not None:
            self._bitmap._rendered = False
        self._ops.append(data)

    def _op(self, data, paint=None):
        p = paint if paint is not None else getattr(self, "_paint", None)
        if p is not None and hasattr(p, "_data"):
            data["paint"] = p._data()
        else:
            data["paint"] = None
        self._append(data)

    def _draw(self, paint):
        self._paint = paint

    def getWidth(self):
        if self._bitmap is not None:
            return self._bitmap.width
        return self._width

    def getHeight(self):
        if self._bitmap is not None:
            return self._bitmap.height
        return self._height

    def save(self):
        self._save_count += 1
        self._append({"op": "save"})
        return self._save_count

    def getSaveCount(self):
        return self._save_count

    def restore(self):
        if self._save_count > 0:
            self._save_count -= 1
        self._append({"op": "restore"})

    def restoreToCount(self, count):
        target = max(0, int(count) - 1)
        self._save_count = target
        self._append({"op": "restore_to", "count": target})

    def translate(self, dx, dy):
        self._append({"op": "translate", "dx": float(dx), "dy": float(dy)})

    def rotate(self, degrees, px=0.0, py=0.0):
        self._append({"op": "rotate", "deg": float(degrees), "px": float(px), "py": float(py)})

    def scale(self, sx, sy, px=0.0, py=0.0):
        self._append({"op": "scale", "sx": float(sx), "sy": float(sy), "px": float(px), "py": float(py)})

    def clipRect(self, *args):
        if len(args) >= 4:
            r = [float(args[0]), float(args[1]), float(args[2]), float(args[3])]
        elif len(args) >= 1 and hasattr(args[0], "left"):
            rect = args[0]
            r = [float(rect.left), float(rect.top), float(rect.right), float(rect.bottom)]
        else:
            return True
        self._append({"op": "clip_rect", "rect": r})
        return True

    def clipPath(self, path, *args):
        return True

    def drawColor(self, color, mode=None):
        self._append({"op": "color", "color": int(color) & 0xFFFFFFFF})

    def drawRoundRect(self, *args):
        if len(args) == 4:
            rect, rx, ry, paint = args
            r = [float(rect.left), float(rect.top), float(rect.right), float(rect.bottom)]
        elif len(args) >= 7:
            l, t, ri, b, rx, ry, paint = args[:7]
            r = [float(l), float(t), float(ri), float(b)]
        else:
            return
        self._draw(paint)
        self._op({"op": "rrect", "rect": r, "rx": float(rx), "ry": float(ry)}, paint)

    def drawRect(self, *args):
        if len(args) == 2:
            rect, paint = args
            r = [float(rect.left), float(rect.top), float(rect.right), float(rect.bottom)]
        elif len(args) >= 5:
            l, t, ri, b, paint = args[:5]
            r = [float(l), float(t), float(ri), float(b)]
        else:
            return
        self._draw(paint)
        self._op({"op": "rect", "rect": r}, paint)

    def drawCircle(self, cx, cy, radius, paint):
        self._draw(paint)
        self._op({"op": "circle", "cx": float(cx), "cy": float(cy), "radius": float(radius)}, paint)

    def drawLine(self, x1, y1, x2, y2, paint):
        self._draw(paint)
        self._op({"op": "line", "from": [float(x1), float(y1)], "to": [float(x2), float(y2)]}, paint)

    def drawArc(self, rect, start, sweep, use_center, paint):
        self._draw(paint)
        self._op({"op": "arc", "rect": [float(rect.left), float(rect.top), float(rect.right), float(rect.bottom)],
                  "start": float(start), "sweep": float(sweep)}, paint)

    def drawPath(self, path, paint):
        if path is None:
            return
        segs = path._path_segs() if hasattr(path, "_path_segs") else []
        if not segs:
            return
        self._draw(paint)
        self._op({"op": "path", "segs": segs}, paint)

    def drawText(self, text, x, y, paint):
        self._draw(paint)
        self._op({"op": "text", "text": str(text), "x": float(x), "y": float(y)}, paint)

    def drawBitmap(self, bitmap, *args):
        if bitmap is None or not isinstance(bitmap, Bitmap) or bitmap._recycled:
            return
        bitmap._render()
        if bitmap._id is None:
            return
        if len(args) >= 2 and (args[0] is None or hasattr(args[0], "left")) and hasattr(args[1], "left"):
            src, dst = args[0], args[1]
            paint = args[2] if len(args) > 2 else None
            op = {
                "op": "bitmap",
                "bitmap": bitmap._id,
                "dst": [float(dst.left), float(dst.top), float(dst.right), float(dst.bottom)],
            }
            if src is not None:
                op["src"] = [float(src.left), float(src.top), float(src.right), float(src.bottom)]
            self._draw(paint)
            self._op(op, paint)
        elif len(args) >= 2:
            left, top = args[0], args[1]
            paint = args[2] if len(args) > 2 else None
            self._draw(paint)
            self._op({"op": "bitmap", "bitmap": bitmap._id, "x": float(left), "y": float(top)}, paint)



class _UiClassMeta(type):
    def getClass(cls):
        import tg_java
        return tg_java.JavaClassInfo(getattr(cls, "_java_name", cls.__name__), cls)

    def getDeclaredMethod(cls, name, *args):
        return cls.getClass().getDeclaredMethod(name, *args)

    def getMethod(cls, name, *args):
        return cls.getClass().getMethod(name, *args)

    def getDeclaredMethods(cls):
        return cls.getClass().getDeclaredMethods()

    def getMethods(cls):
        return cls.getClass().getMethods()

    def getDeclaredField(cls, name):
        return cls.getClass().getDeclaredField(name)

    def getField(cls, name):
        return cls.getClass().getField(name)

    def getDeclaredFields(cls):
        return cls.getClass().getDeclaredFields()

    def getFields(cls):
        return cls.getClass().getFields()

    def getDeclaredConstructors(cls):
        return cls.getClass().getDeclaredConstructors()

    def getDeclaredConstructor(cls, *args):
        return cls.getClass().getDeclaredConstructor(*args)

    def getName(cls):
        return getattr(cls, "_java_name", cls.__name__)

    def getSimpleName(cls):
        return cls.getName().rsplit(".", 1)[-1].split("$")[-1]

    def getSuperclass(cls):
        return cls.getClass().getSuperclass()

    def isInstance(cls, value):
        return isinstance(value, cls)

    def __getattr__(cls, item):
        if item.startswith("__"):
            raise AttributeError(item)
        created = _compat.LenientMeta(item, (), {})
        setattr(cls, item, created)
        return created


class _ThemeMeta(type):
    def __getattr__(cls, item):
        if item.startswith("key_"):
            return "windowFg"
        if item.startswith("__"):
            raise AttributeError(item)
        return _compat.Stub("Theme." + item)


class Gravity:
    LEFT = 3
    TOP = 48
    RIGHT = 5
    BOTTOM = 80
    CENTER = 17
    CENTER_VERTICAL = 16
    CENTER_HORIZONTAL = 1
    NO_GRAVITY = 0
    START = 8388611
    END = 8388613
    FILL = 119
    FILL_HORIZONTAL = 7
    FILL_VERTICAL = 112


class LayoutParams:
    MATCH_PARENT = -1
    WRAP_CONTENT = -2

    def __init__(self, width=-2, height=-2, gravity=None):
        if isinstance(width, LayoutParams):
            source = width
            width, height, gravity = source.width, source.height, source.gravity
            self.weight = getattr(source, "weight", 0.0)
            self.margins = list(getattr(source, "margins", [0, 0, 0, 0]))
        else:
            self.weight = 0.0
            self.margins = [0, 0, 0, 0]
        self.width = width
        self.height = height
        self.gravity = gravity

    def setMargins(self, left, top, right, bottom):
        self.margins = [int(left), int(top), int(right), int(bottom)]
        return self


class LayoutHelper:
    MATCH_PARENT = -1
    WRAP_CONTENT = -2

    @staticmethod
    def _size(value):
        value = float(value or 0)
        return int(value) if value < 0 else int(dp(value))

    @staticmethod
    def _build(width, height, gravity, margins):
        params = LayoutParams(LayoutHelper._size(width), LayoutHelper._size(height), gravity)
        if margins:
            values = [int(dp(float(m or 0))) for m in (list(margins) + [0, 0, 0, 0])[:4]]
            params.setMargins(*values)
        return params

    @staticmethod
    def createLinear(width=-1, height=-2, *args):
        args = list(args)
        weight = 0.0
        gravity = None
        if args and isinstance(args[0], float):
            weight = args.pop(0)
        if len(args) in (1, 5):
            gravity = int(args.pop(0))
        params = LayoutHelper._build(width, height, gravity, args)
        params.weight = weight
        return params

    @staticmethod
    def createFrame(width=-1, height=-2, *args):
        args = list(args)
        gravity = None
        if len(args) in (1, 5):
            gravity = int(args.pop(0))
        return LayoutHelper._build(width, height, gravity, args)

    @staticmethod
    def createRelative(width=-1, height=-2, *args):
        return LayoutHelper._build(width, height, None, list(args)[:4])

    @staticmethod
    def createScroll(width=-1, height=-2, gravity=None, *args):
        return LayoutHelper._build(width, height, gravity, list(args)[:4])

    createLinearRelatively = createLinear
    createFrameRelatively = createFrame


class ViewPropertyAnimator:
    def __init__(self, view):
        self._view = view
        self._alpha = None
        self._tx = None
        self._ty = None
        self._duration = None
        self._delay = 0
        self._props = {}
        self._end = []
        self._begin = []
        self._listener = None

    def _prop(self, name, value):
        self._props[name] = float(value)
        return self

    def scaleX(self, value):
        return self._prop("ScaleX", value)

    def scaleY(self, value):
        return self._prop("ScaleY", value)

    def rotation(self, value):
        return self._prop("Rotation", value)

    def rotationX(self, value):
        return self._prop("RotationX", value)

    def rotationY(self, value):
        return self._prop("RotationY", value)

    def translationZ(self, value):
        return self._prop("TranslationZ", value)

    def x(self, value):
        return self._prop("X", value)

    def y(self, value):
        return self._prop("Y", value)

    def z(self, value):
        return self._prop("Z", value)

    def scaleXBy(self, value):
        return self._prop("ScaleX", self._current("ScaleX", 1.0) + float(value))

    def scaleYBy(self, value):
        return self._prop("ScaleY", self._current("ScaleY", 1.0) + float(value))

    def rotationBy(self, value):
        return self._prop("Rotation", self._current("Rotation", 0.0) + float(value))

    def alphaBy(self, value):
        return self.alpha(self._current("Alpha", 1.0) + float(value))

    def translationXBy(self, value):
        return self.translationX(self._current("TranslationX", 0.0) + float(value))

    def translationYBy(self, value):
        return self.translationY(self._current("TranslationY", 0.0) + float(value))

    def _current(self, name, default):
        getter = getattr(self._view, "get" + name, None)
        try:
            return float(getter()) if callable(getter) else default
        except Exception:
            return default

    def setStartDelay(self, ms):
        self._delay = max(0, int(ms))
        return self

    def getStartDelay(self):
        return self._delay

    def getDuration(self):
        return self._duration if self._duration is not None else 200

    def setListener(self, listener):
        self._listener = listener
        return self

    def setUpdateListener(self, listener):
        return self

    def withStartAction(self, action):
        self._begin.append(action)
        return self

    def withEndAction(self, action):
        self._end.append(action)
        return self

    def _call(self, target, name, *args):
        method = getattr(target, name, None)
        call = method if callable(method) else getattr(target, "run", None) or target
        try:
            call(*args) if callable(call) else None
        except Exception:
            import traceback
            traceback.print_exc()

    def alpha(self, value):
        self._alpha = float(value)
        return self

    def translationX(self, value):
        self._tx = float(value)
        return self

    def translationY(self, value):
        self._ty = float(value)
        return self

    def setDuration(self, ms):
        self._duration = int(ms)
        return self

    def setInterpolator(self, i):
        return self

    def withLayer(self):
        return self

    def start(self):
        import _extera
        duration = self._duration if self._duration is not None else 200
        listener = self._listener

        def run():
            for action in self._begin:
                self._call(action, "run")
            if listener is not None:
                self._call(listener, "onAnimationStart", self)
            self._view._apply({
                "op": "animate",
                "alpha": self._alpha,
                "tx": self._tx,
                "ty": self._ty,
                "duration": duration,
            })
            for name, value in self._props.items():
                setter = getattr(self._view, "set" + name, None)
                if callable(setter):
                    try:
                        setter(value)
                    except Exception:
                        pass
            if self._end or listener is not None:
                def finish():
                    for action in self._end:
                        self._call(action, "run")
                    if listener is not None:
                        self._call(listener, "onAnimationEnd", self)
                _extera.run_on_main(finish, int(duration))
        if self._delay:
            _extera.run_on_main(run, int(self._delay))
        else:
            run()

    def cancel(self):
        self._view._apply({"op": "animate_cancel"})


class _UiHybridMethod:
    def __init__(self, fn):
        self._fn = fn

    def __get__(self, obj, owner):
        target = obj if obj is not None else owner
        return lambda *args, **kwargs: self._fn(target, *args, **kwargs)


class View(metaclass=_UiClassMeta):
    _java_name = "android.view.View"
    VISIBLE = 0
    INVISIBLE = 4
    GONE = 8
    SCALE_X = "scaleX"
    SCALE_Y = "scaleY"
    ALPHA = "alpha"
    TRANSLATION_X = "translationX"
    TRANSLATION_Y = "translationY"

    @_UiHybridMethod
    def getClass(target):
        import tg_java
        cls = target if isinstance(target, type) else type(target)
        return tg_java.JavaClassInfo(getattr(cls, "_java_name", cls.__name__), cls)

    def dispatchDraw(self, canvas):
        return None

    def __getattr__(self, item):
        if item.startswith("__") or item.startswith("_"):
            raise AttributeError(item)
        return _compat.lenient(type(self).__name__, item)

    class OnClickListener:
        def onClick(self, view):
            pass

    def __init__(self, context=None):
        self._id = _nid()
        try:
            import extera_host
            _owners[self._id] = extera_host.owner_now()
        except Exception:
            _owners[self._id] = "<unknown>"
        with _lock:
            _views[self._id] = self
        self._children = []
        self._parent = None
        self._click = None
        self._sheet = None
        self._live = False
        self._props = {
            "type": "view",
            "visible": True,
            "visibility": 0,
            "padding": None,
            "bg": None,
        }

    def _set_prop(self, key, value, op=None):
        self._props[key] = value
        if op:
            op["id"] = self._id
            self._apply(op)

    def _apply(self, op):
        if self._live:
            op["id"] = self._id
            _send_update(op)

    def _data(self):
        return dict(self._props)

    def setVisibility(self, visibility):
        visible = visibility == 0
        self._set_prop("visibility", int(visibility), {"op": "visibility", "value": int(visibility)})

    def setAlpha(self, alpha):
        self._apply({"op": "alpha", "value": float(alpha)})

    def setTranslationX(self, value):
        self._apply({"op": "translation_x", "value": float(value)})

    def setTranslationY(self, value):
        self._apply({"op": "translation_y", "value": float(value)})

    def setOnTouchListener(self, listener):
        self._touch = listener

    def setClipChildren(self, value):
        pass

    def setClipToPadding(self, value):
        pass

    def setMinimumHeight(self, value):
        self._props["min_height"] = int(value)

    def setPivotX(self, value):
        self._pivot_x = float(value)

    def setPivotY(self, value):
        self._pivot_y = float(value)

    def resetPivot(self):
        self._pivot_x = 0.0
        self._pivot_y = 0.0

    def setScaleX(self, value):
        self._scale_x = float(value)

    def setScaleY(self, value):
        self._scale_y = float(value)

    def getScaleX(self):
        return float(getattr(self, "_scale_x", 1.0))

    def getScaleY(self):
        return float(getattr(self, "_scale_y", 1.0))

    def setAnimationOffsetX(self, value):
        self._anim_offset_x = float(value)

    def getParent(self):
        return self._parent

    def getTop(self):
        return int(getattr(self, "_top", 0))

    def getBottom(self):
        return int(getattr(self, "_bottom", self.getHeight()))

    def getLocationOnScreen(self, out=None):
        x = int(getattr(self, "_screen_x", 0))
        y = int(getattr(self, "_screen_y", 0))
        if out is not None:
            try:
                out[0] = x
                out[1] = y
            except Exception:
                pass
            return out
        return [x, y]

    def isAttachedToWindow(self):
        return True

    def getViewTreeObserver(self):
        import tg_java_more5
        obs = getattr(self, "_vto", None)
        if obs is None:
            obs = tg_java_more5.ViewTreeObserver(self)
            self._vto = obs
        return obs

    def setLayoutParams(self, params):
        if params is None:
            return
        gravity = getattr(params, "gravity", None)
        self._apply({"op": "params",
                     "w": int(getattr(params, "width", -2)),
                     "h": int(getattr(params, "height", -2)),
                     "gravity": int(gravity) if gravity is not None else None})

    def setBackgroundColor(self, color):
        self._props["bg"] = ColorDrawable(color)._data()
        self._apply({"op": "bg", "value": self._props["bg"]})

    def setBackground(self, drawable):
        data = drawable._data() if hasattr(drawable, "_data") else None
        self._props["bg"] = data
        self._apply({"op": "bg", "value": data})

    def setBackgroundDrawable(self, drawable):
        self.setBackground(drawable)

    def setPadding(self, left, top, right, bottom):
        self._props["padding"] = [int(left), int(top), int(right), int(bottom)]
        self._apply({"op": "padding", "value": self._props["padding"]})

    def setOnClickListener(self, listener):
        self._click = listener

    def setOnLongClickListener(self, listener):
        self._long_click = listener

    def performClick(self):
        _fire_click(self)
        return self._click is not None

    def callOnClick(self):
        return self.performClick()

    def hasOnClickListeners(self):
        return self._click is not None

    def animate(self):
        return ViewPropertyAnimator(self)

    def invalidate(self):
        pass

    def postInvalidate(self):
        pass

    def requestLayout(self):
        pass

    def forceLayout(self):
        pass

    def measure(self, width_spec, height_spec):
        pass

    def bringToFront(self):
        self._apply({"op": "bring_to_front"})

    def post(self, action, delay=0):
        from android_utils import run_on_ui_thread
        run_on_ui_thread(action, delay)
        return True

    def setTag(self, tag):
        self._tag = tag

    def getTag(self):
        return getattr(self, "_tag", None)

    def getId(self):
        return self._id

    def setId(self, view_id):
        pass

    def setEnabled(self, enabled):
        self._props["enabled"] = bool(enabled)
        self._apply({"op": "enabled", "value": bool(enabled)})

    def getContext(self):
        from android_utils import get_context
        return get_context()

    def getParent(self):
        return self._parent


class ViewGroup(View):
    def __init__(self, context=None):
        View.__init__(self, context)
        self._props["type"] = "viewgroup"

    def setGravity(self, gravity):
        self._props["child_gravity"] = int(gravity)
        self._apply({"op": "child_gravity", "value": int(gravity)})

    def addView(self, child, params=None, index=None):
        if child is None:
            return
        if isinstance(params, int):
            index, params = params, None
        if not isinstance(child, View):
            _compat_log("addView: %s is not a view, a placeholder is used" % type(child).__name__)
            child = View(None)
        if child._parent is not None and child._parent is not self:
            child._parent.removeView(child)
        child._parent = self
        entry = {"view": child, "params": params}
        if index is None or index >= len(self._children):
            self._children.append(entry)
        else:
            self._children.insert(max(0, index), entry)
        if self._live:
            child._sheet = self._sheet
            child._live = True
            payload = {
                "op": "add_view",
                "parent": self._id,
                "index": self._children.index(entry),
                "view": _node(child, entry["params"]),
            }
            _send_update(payload)

    def removeView(self, child):
        for entry in list(self._children):
            if entry["view"] is child:
                self._children.remove(entry)
                child._parent = None
                child._live = False
                child._sheet = None
                self._apply_children()

    def removeAllViews(self):
        for entry in self._children:
            entry["view"]._parent = None
            entry["view"]._live = False
            entry["view"]._sheet = None
        self._children = []
        self._apply_children()

    def _apply_children(self):
        if self._live:
            _send_update({"op": "children", "id": self._id,
                          "children": [_child(e) for e in self._children]})

    def getChildAt(self, index):
        if 0 <= index < len(self._children):
            return self._children[index]["view"]
        return None

    def getChildCount(self):
        return len(self._children)


class LinearLayout(ViewGroup):
    HORIZONTAL = 0
    VERTICAL = 1

    class LayoutParams(LayoutParams):
        def __init__(self, width=-2, height=-2, weight=0.0, *args):
            LayoutParams.__init__(self, width, height)
            if not isinstance(width, LayoutParams):
                try:
                    self.weight = float(weight or 0.0)
                except (TypeError, ValueError):
                    self.weight = 0.0

    def __init__(self, context=None):
        ViewGroup.__init__(self, context)
        self._props["type"] = "linearlayout"
        self._props["orientation"] = 0

    def setOrientation(self, orientation):
        self._set_prop("orientation", int(orientation), {"op": "orientation", "value": int(orientation)})


class FrameLayout(ViewGroup):
    class LayoutParams(LayoutParams):
        pass

    def __init__(self, context=None):
        ViewGroup.__init__(self, context)
        self._props["type"] = "framelayout"


class ScrollView(ViewGroup):
    def __init__(self, context=None):
        ViewGroup.__init__(self, context)
        self._props["type"] = "scrollview"

    def scrollTo(self, x, y):
        self._apply({"op": "scroll_to", "x": int(x), "y": int(y)})


class TextView(View):
    def __init__(self, context=None, text=None):
        View.__init__(self, context)
        self._props.update({
            "type": "textview",
            "text": text if text is not None else "",
            "color": None,
            "size": None,
            "bold": False,
            "gravity": None,
            "single_line": False,
            "max_lines": None,
        })

    def setText(self, text):
        self._set_prop("text", str(text if text is not None else ""),
                       {"op": "text", "value": str(text if text is not None else "")})

    def set_text(self, text):
        self.setText(text)

    def append(self, text):
        self.setText((self._props.get("text") or "") + str(text))

    def setTextColor(self, color):
        self._set_prop("color", int(color), {"op": "color", "value": int(color)})

    def setTextSize(self, unit_or_size, size=None):
        if size is None:
            size = unit_or_size
        elif int(unit_or_size or 0) == 0:
            self.setTextSizePx(size)
            return
        self._set_prop("size", dp(size), {"op": "size", "value": dp(size)})

    def setTextSizePx(self, px):
        self._set_prop("size", int(px), {"op": "size", "value": int(px)})

    def setTypeface(self, typeface, style=None):
        if style is not None:
            typeface = style
        try:
            bold = int(typeface) in (Typeface.DEFAULT_BOLD, Typeface.BOLD) if typeface is not None else False
        except Exception:
            bold = False
        self._set_prop("bold", bold, {"op": "bold", "value": bold})

    def setGravity(self, gravity):
        self._set_prop("gravity", int(gravity), {"op": "gravity", "value": int(gravity)})

    def setSingleLine(self, single=True):
        self._set_prop("single_line", bool(single), {"op": "single_line", "value": bool(single)})

    def setLines(self, lines):
        self._props["max_lines"] = int(lines)
        self._apply({"op": "max_lines", "value": int(lines)})

    def setMaxLines(self, lines):
        self.setLines(lines)

    def setLineSpacing(self, add, mult):
        self._apply({"op": "line_spacing", "add": float(add), "mult": float(mult)})

    def getText(self):
        return self._props.get("text", "")


class EditText(TextView):
    def __init__(self, context=None):
        TextView.__init__(self, context)
        self._props["type"] = "edittext"
        self._props["hint"] = ""
        self._watchers = []

    def setHint(self, hint):
        self._set_prop("hint", str(hint), {"op": "hint", "value": str(hint)})

    def addTextChangedListener(self, watcher):
        if watcher is not None:
            self._watchers.append(watcher)


class Button(TextView):
    def __init__(self, context=None, text=None):
        TextView.__init__(self, context, text)
        self._props["type"] = "button"


class CompoundButton(Button):
    def __init__(self, context=None, text=None):
        Button.__init__(self, context, text)
        self._props["type"] = "checkbox"
        self._props["checked"] = False
        self._checked_listener = None

    class OnCheckedChangeListener:
        def onCheckedChanged(self, button, checked):
            pass

    def setChecked(self, checked, *args):
        self._set_prop("checked", bool(checked), {"op": "checked", "value": bool(checked)})

    def isChecked(self):
        return bool(self._props.get("checked"))

    def toggle(self):
        self.setChecked(not self.isChecked())

    def setOnCheckedChangeListener(self, listener):
        self._checked_listener = listener


class CheckBox(CompoundButton):
    pass


class Switch(CompoundButton):
    def __init__(self, context=None, text=None):
        CompoundButton.__init__(self, context, text)
        self._props["type"] = "switch"


class SeekBar(View):
    def __init__(self, context=None, *args):
        View.__init__(self, context)
        self._props.update({"type": "seekbar", "max": 100, "min": 0, "progress": 0})
        self._seek_listener = None

    class OnSeekBarChangeListener:
        def onProgressChanged(self, seek_bar, progress, from_user):
            pass

        def onStartTrackingTouch(self, seek_bar):
            pass

        def onStopTrackingTouch(self, seek_bar):
            pass

    def setMax(self, value):
        self._set_prop("max", int(value), {"op": "max", "value": int(value)})

    def getMax(self):
        return int(self._props.get("max") or 0)

    def setMin(self, value):
        self._set_prop("min", int(value), {"op": "min", "value": int(value)})

    def getMin(self):
        return int(self._props.get("min") or 0)

    def setProgress(self, value, *args):
        self._set_prop("progress", int(value), {"op": "progress", "value": int(value)})

    def getProgress(self):
        return int(self._props.get("progress") or 0)

    def incrementProgressBy(self, diff):
        self.setProgress(self.getProgress() + int(diff))

    def setOnSeekBarChangeListener(self, listener):
        self._seek_listener = listener


class ProgressBar(SeekBar):
    def __init__(self, context=None, *args):
        SeekBar.__init__(self, context)
        self._props["type"] = "progressbar"
        self._props["indeterminate"] = False

    def setIndeterminate(self, value):
        self._set_prop("indeterminate", bool(value), {"op": "indeterminate", "value": bool(value)})

    def isIndeterminate(self):
        return bool(self._props.get("indeterminate"))


class ImageView(View):
    def __init__(self, context=None):
        View.__init__(self, context)
        self._props.update({"type": "imageview", "bitmap": None})

    def setImageBitmap(self, bitmap):
        if bitmap is None:
            return
        bitmap._render()
        self._set_prop("bitmap", bitmap._id, {"op": "bitmap", "value": bitmap._id})


class TextWatcher:
    def beforeTextChanged(self, s, start, before, count):
        pass

    def onTextChanged(self, s, start, before, count):
        pass

    def afterTextChanged(self, s):
        pass


class DecelerateInterpolator:
    def __init__(self, *args):
        pass


class OvershootInterpolator:
    def __init__(self, *args):
        pass


def _child(entry):
    return {
        "params": _params(entry["params"]),
        "view": _node(entry["view"], entry["params"]),
    }


def _params(params):
    if params is None:
        return {}
    gravity = getattr(params, "gravity", None)
    return {
        "w": int(getattr(params, "width", -2)),
        "h": int(getattr(params, "height", -2)),
        "gravity": int(gravity) if gravity is not None else None,
        "margins": [int(m) for m in getattr(params, "margins", [0, 0, 0, 0])],
        "weight": float(getattr(params, "weight", 0.0) or 0.0),
    }


def _node(view, params=None):
    data = view._data()
    data["id"] = view._id
    rows = getattr(view, "_tg_plg_rows", None)
    if callable(rows):
        data["type"] = "linearlayout"
        data["orientation"] = 1
        data["children"] = []
        for index, row in enumerate(rows()):
            line = {"type": "linearlayout", "orientation": 0, "id": -(view._id * 1000 + index),
                    "visible": True, "visibility": 0, "padding": None, "bg": None,
                    "children": [_child(row[c]) for c in sorted(row)]}
            data["children"].append({"view": line, "params": {"w": -1, "h": -2}})
        return data
    data["children"] = [_child(e) for e in view._children]
    return data



class _SheetHandle:
    def __init__(self, sheet_id):
        self._sheet_id = sheet_id

    def setCanDismissWithSwipe(self, value):
        return self

    def setAllowNestedScroll(self, value):
        return self

    def setOnDismissListener(self, listener, owner=None):
        _sheets[self._sheet_id] = {"dismiss": listener, "owner": owner if owner is not None else self}
        return self

    def dismiss(self):
        native = _native("views_dismiss_sheet")
        if native is not None:
            try:
                native(self._sheet_id)
            except Exception:
                pass

    def onDismiss(self):
        handle_sheet_closed(self._sheet_id)


def _show_sheet(root, style, title=""):
    import tg_webview
    web = tg_webview.find_webview(root)
    if web is not None:
        return web.open(title)
    with _lock:
        _ids[0] += 1
        sheet_id = _ids[0]
    tree = _node(root)
    payload = {"id": sheet_id, "style": style, "root": tree, "title": str(title or "")}
    _mark_live(root, sheet_id)
    native = _native("views_show_sheet")
    if native is None:
        return None
    try:
        native(json.dumps(payload, ensure_ascii=False, default=lambda value: None))
    except Exception as e:
        _compat_log("sheet failed: %s" % e)
        return None
    return _SheetHandle(sheet_id)


def _compat_log(text):
    try:
        import _extera
        _extera.log("views: " + str(text))
    except Exception:
        pass


_overlays = {}


def _overlay_geometry(params):
    def number(name, default):
        try:
            return int(getattr(params, name, default))
        except Exception:
            return default
    return {"x": number("x", 0), "y": number("y", 0), "width": number("width", -2),
            "height": number("height", -2), "gravity": number("gravity", 0)}


def show_overlay(view, params=None):
    if view is None:
        return None
    key = id(view)
    if key in _overlays:
        return update_overlay(view, params)
    with _lock:
        _ids[0] += 1
        overlay_id = _ids[0]
    payload = {"id": overlay_id, "root": _node(view)}
    payload.update(_overlay_geometry(params))
    _mark_live(view, overlay_id)
    native = _native("views_show_overlay")
    if native is None:
        return None
    _overlays[key] = overlay_id
    _sheets[overlay_id] = {"dismiss": None, "owner": view, "overlay": key}
    try:
        native(json.dumps(payload, ensure_ascii=False))
    except Exception:
        _overlays.pop(key, None)
        return None
    return None


def update_overlay(view, params=None):
    overlay_id = _overlays.get(id(view))
    if overlay_id is None:
        return None
    payload = {"id": overlay_id}
    payload.update(_overlay_geometry(params))
    native = _native("views_update_overlay")
    if native is not None:
        try:
            native(json.dumps(payload))
        except Exception:
            pass
    return None


def remove_overlay(view):
    overlay_id = _overlays.pop(id(view), None)
    if overlay_id is None:
        return None
    native = _native("views_remove_overlay")
    if native is not None:
        try:
            native(int(overlay_id))
        except Exception:
            pass
    return None


def _mark_live(view, sheet_id):
    view._sheet = sheet_id
    view._live = True
    for entry in view._children:
        _mark_live(entry["view"], sheet_id)


class _SheetBuilder:
    def __init__(self, context=None, *args):
        self._context = context
        self._view = None
        self._title = None
        self._items = None
        self._icons = None
        self._listener = None
        self._dismiss = None

    def setCustomView(self, view, *args):
        self._view = view
        return self

    def setTitle(self, title, *args):
        self._title = None if title is None else str(title)
        return self

    def setItems(self, items, icons=None, listener=None, *args):
        if listener is None and icons is not None and not isinstance(icons, (list, tuple)) \
                and not hasattr(icons, "__len__"):
            icons, listener = None, icons
        self._items = [str(x) for x in (items or [])]
        self._icons = icons
        self._listener = listener
        return self

    def setOnDismissListener(self, listener):
        self._dismiss = listener
        return self

    def create(self):
        sheet = BottomSheet(self._context, False)
        if self._title:
            sheet.setTitle(self._title)
        if self._dismiss is not None:
            sheet.setOnDismissListener(self._dismiss)
        if self._items is not None and self._view is None:
            sheet._choice = (self._items, self._listener)
        elif self._items is not None:
            layout = LinearLayout(self._context)
            layout.setOrientation(LinearLayout.VERTICAL)
            for index, text in enumerate(self._items):
                row = TextView(self._context)
                row.setText(text)
                row.setPadding(24, 14, 24, 14)
                listener = self._listener

                def click(view, index=index, listener=listener):
                    sheet.dismiss()
                    call_listener(listener, "onClick", sheet, index)
                row.setOnClickListener(click)
                layout.addView(row)
            if self._view is not None:
                layout.addView(self._view)
            sheet.setCustomView(layout)
        elif self._view is not None:
            sheet.setCustomView(self._view)
        return sheet

    def show(self):
        sheet = self.create()
        sheet.show()
        return sheet

    def __getattr__(self, item):
        if item.startswith("_"):
            raise AttributeError(item)
        return lambda *args, **kwargs: self


class BottomSheet(metaclass=_UiClassMeta):
    _java_name = "org.telegram.ui.ActionBar.BottomSheet"
    Builder = _SheetBuilder

    def __init__(self, context=None, need_focus=False, *args):
        self._context = context
        self._custom = None
        self._title = ""
        self._handle = None
        self._dismiss = None
        self._options = {"cancelable": True, "swipe": True, "outside": True}
        self._choice = None

    def getContext(self):
        return self._context

    def setCustomView(self, view, *args):
        self._custom = view

    setContentView = setCustomView

    def getCustomView(self):
        return self._custom

    getContentView = getCustomView

    def setTitle(self, title, *args):
        self._title = "" if title is None else str(title)

    def getTitleView(self):
        view = TextView(self._context)
        view.setText(self._title)
        return view

    def show(self):
        if self._handle is not None:
            return
        if self._choice is not None and self._custom is None:
            self._show_choice()
            return
        root = self._custom
        if root is None:
            root = LinearLayout(self._context)
        handle = _show_sheet(root, "sheet", self._title)
        if handle is None:
            return
        self._handle = handle
        if isinstance(handle, _SheetHandle):
            handle.setOnDismissListener(self._closed, self)

    def _show_choice(self):
        import ui.alert as alert
        items, listener = self._choice
        builder = alert.AlertDialogBuilder(None)
        if self._title:
            builder.set_title(self._title)

        def picked(dialog, which):
            call_listener(listener, "onClick", self, which)
        builder.set_items(list(items), picked)
        builder.set_cancelable(bool(self._options.get("cancelable", True)))
        builder.set_on_dismiss_listener(lambda *args: self._closed())
        self._handle = builder
        builder.show()

    def _closed(self, *args):
        self._handle = None
        if self._dismiss is not None:
            call_listener(self._dismiss, "onDismiss", self)

    def isShowing(self):
        return self._handle is not None

    def dismiss(self, *args):
        handle = self._handle
        if handle is not None:
            handle.dismiss() if hasattr(handle, "dismiss") else handle.close()

    close = dismiss
    dismissInternal = dismiss
    dismissWithButtonClick = dismiss

    def setOnDismissListener(self, listener):
        self._dismiss = listener

    def setOnHideListener(self, listener):
        self._dismiss = listener

    def setCancelable(self, value):
        self._options["cancelable"] = bool(value)

    def setCanceledOnTouchOutside(self, value):
        self._options["outside"] = bool(value)

    def setCanDismissWithSwipe(self, value):
        self._options["swipe"] = bool(value)

    def canDismissWithSwipe(self):
        return self._options["swipe"]

    def canDismissWithTouchOutside(self):
        return self._options["outside"]

    def setApplyTopPadding(self, value):
        pass

    def setApplyBottomPadding(self, value):
        pass

    def fixNavigationBar(self, *args):
        pass

    def setBackgroundColor(self, color):
        pass

    def getContainerView(self):
        return self._custom

    getContainer = getContainerView
    getSheetContainer = getContainerView

    def getWindow(self):
        import tg_context
        return tg_context.Window()

    def __getattr__(self, item):
        if item.startswith("__") or item.startswith("_"):
            raise AttributeError(item)
        return _compat.lenient("BottomSheet", item)


def _android_listener(listener):
    if listener is None:
        return None
    on_click = getattr(listener, "onClick", None)
    if callable(on_click):
        return lambda dialog, which: on_click(dialog, which)
    if callable(listener):
        return lambda dialog, which: listener(dialog, which)
    return None


class AlertDialog(metaclass=_UiClassMeta):
    BUTTON_POSITIVE = -1
    BUTTON_NEGATIVE = -2
    BUTTON_NEUTRAL = -3

    class Builder:
        def __init__(self, context=None, *args):
            self._view = None
            self._title = ""
            self._message = None
            self._items = None
            self._items_listener = None
            self._buttons = []
            self._cancelable = True
            self._dismiss = None
            self._native = None

        def setView(self, view, *args):
            self._view = view
            return self

        def setTitle(self, title):
            self._title = str(title or "")
            return self

        def setMessage(self, message):
            self._message = str(message or "")
            return self

        def setItems(self, items, listener=None, *args):
            self._items = [str(x) for x in (items or [])]
            self._items_listener = listener
            return self

        def setPositiveButton(self, text, listener=None):
            self._buttons.append(("positive", str(text or ""), listener))
            return self

        def setNegativeButton(self, text, listener=None):
            self._buttons.append(("negative", str(text or ""), listener))
            return self

        def setNeutralButton(self, text, listener=None):
            self._buttons.append(("neutral", str(text or ""), listener))
            return self

        def setCancelable(self, value):
            self._cancelable = bool(value)
            return self

        def setOnDismissListener(self, listener):
            self._dismiss = listener
            return self

        def __getattr__(self, item):
            if item.startswith("_"):
                raise AttributeError(item)
            return lambda *args, **kwargs: self

        def create(self):
            return self

        def getButton(self, which):
            return _compat.Stub("AlertDialog.button")

        def dismiss(self):
            if self._native is not None:
                try:
                    self._native.dismiss()
                except Exception:
                    pass

        def show(self):
            if self._view is not None:
                return _show_sheet(self._view, "alert", self._title or "")
            import ui.alert as alert
            builder = alert.AlertDialogBuilder(None)
            if self._title:
                builder.set_title(self._title)
            if self._message:
                builder.set_message(self._message)
            if self._items:
                builder.set_items(self._items, _android_listener(self._items_listener))
            for kind, text, listener in self._buttons:
                wrapped = _android_listener(listener)
                if kind == "positive":
                    builder.set_positive_button(text, wrapped)
                elif kind == "negative":
                    builder.set_negative_button(text, wrapped)
                else:
                    builder.set_neutral_button(text, wrapped)
            builder.set_cancelable(self._cancelable)
            if self._dismiss is not None:
                on_dismiss = getattr(self._dismiss, "onDismiss", self._dismiss)
                builder.set_on_dismiss_listener(lambda *args: on_dismiss(self))
            self._native = builder
            builder.show()
            return self

    def __init__(self, *args):
        pass


class _Theme(metaclass=_ThemeMeta):
    key_windowBackgroundWhiteBlackText = "windowFg"
    key_windowBackgroundWhiteGrayText = "windowSubFg"
    key_windowBackgroundWhiteValueText = "windowFg"
    key_windowBackgroundWhiteBlueText = "windowActiveTextFg"
    key_windowBackgroundWhiteBlueText4 = "windowActiveTextFg"
    key_featuredStickers_addButton = "windowActiveTextFg"
    key_chats_actionBackground = "windowActiveTextFg"
    key_windowBackgroundWhite = "windowBg"
    key_actionBarDefault = "titleFg"

    @staticmethod
    def getColor(key):
        try:
            return theme_color(key)
        except Exception:
            return 0

    @staticmethod
    def getCurrentThemeName():
        return "desktop"

    def __getattr__(self, item):
        if item.startswith("key_"):
            return "windowFg"
        if item.startswith("__"):
            raise AttributeError(item)
        return _compat.Stub("Theme." + item)


Theme = _Theme()

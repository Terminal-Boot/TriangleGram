import contextlib
import importlib.abc
import importlib.machinery
import importlib.util
import json
import os
import sys
import threading
import traceback
import uuid

import _extera
import _compat


def _install_ssl_roots():
    try:
        import ssl
        import certifi
        bundle = certifi.where()
    except Exception:
        return
    if not os.path.isfile(bundle):
        return
    base = ssl.create_default_context

    def create_default_context(purpose=ssl.Purpose.SERVER_AUTH, *, cafile=None, capath=None, cadata=None):
        context = base(purpose, cafile=cafile, capath=capath, cadata=cadata)
        if cafile is None and capath is None and cadata is None and purpose == ssl.Purpose.SERVER_AUTH:
            try:
                context.load_verify_locations(cafile=bundle)
            except Exception:
                pass
        return context

    ssl.create_default_context = create_default_context
    ssl._create_default_https_context = create_default_context


_install_ssl_roots()

PLUGINS_DIR = ""
SETTINGS_DIR = ""
_lock = threading.RLock()
_records = {}
_send_hooks = {}
_request_hooks = {}
_menu_items = {}
_safe_mode = False
_unknown_allowed = False
_trusted_cache = None
_observers = {}
_plugin_stack = []



def log(message):
    try:
        _extera.log(str(message))
    except Exception:
        pass


def current_plugin_id():
    return _plugin_stack[-1] if _plugin_stack else None


_sbx_push = getattr(_extera, "sbx_push", None)
_sbx_pop = getattr(_extera, "sbx_pop", None)
_sbx_owner = getattr(_extera, "sbx_owner", None)


@contextlib.contextmanager
def _plugin_context(plugin_id):
    _plugin_stack.append(plugin_id)
    token = None
    if _sbx_push is not None and plugin_id:
        token = _sbx_push(str(plugin_id))
    try:
        yield
    finally:
        if token is not None and _sbx_pop is not None:
            _sbx_pop(token)
        _plugin_stack.pop()


def owner_now():
    owner = _sbx_owner
    if owner is None:
        return current_plugin_id() or ""
    try:
        return owner()
    except Exception:
        return "<unknown>"


def owner_scope(owner):
    return _plugin_context(owner if owner else "<unknown>")



def read_metadata(path):
    import tg_elyx
    if tg_elyx.is_elyx(path):
        return tg_elyx.read_meta(path)
    import metadata_parser
    return metadata_parser.read_metadata(path)



def get_setting(plugin_id, key, default=None):
    import plugin_settings
    return plugin_settings.get_setting(plugin_id, key, default)


def set_setting(plugin_id, key, value, reload_settings=False):
    import plugin_settings
    plugin_settings.set_setting(plugin_id, key, value, reload_settings)


def export_settings(plugin_id):
    import plugin_settings
    return plugin_settings.get_settings(plugin_id)


def import_settings(plugin_id, data, reload_settings=True):
    base = _base()
    record = _records.get(plugin_id)
    instance = record.instance if record else None
    if instance is not None:
        _plugin_context(plugin_id).__enter__()
        try:
            instance.import_settings(data or {}, reload_settings)
        except Exception:
            log(f"[{plugin_id}] import_settings failed:\n{traceback.format_exc(limit=4)}")
        finally:
            _plugin_stack.pop()
    else:
        import plugin_settings
        plugin_settings.invalidate(plugin_id)
        for key, value in dict(data or {}).items():
            plugin_settings.set_setting(plugin_id, key, value)
        if reload_settings:
            _extera.settings_changed(plugin_id)


def reload_settings(plugin_id):
    _extera.settings_changed(plugin_id)



def _perm(plugin_id, key, prompt=False, code=None):
    check = globals().get("_tg_plg_perm")
    if check is None:
        return True
    try:
        return bool(check(plugin_id, key, prompt, code))
    except Exception:
        return False


def consent(plugin_id, granted, shown):
    query = globals().get("_tg_plg_query")
    if query is None:
        return False
    try:
        return query("consent", plugin_id, ",".join(granted), ",".join(shown), None) == "true"
    except Exception:
        return False


def _perm_denied(plugin_id, key):
    state = globals().get("_tg_plg_perm_state")
    if state is None:
        return False
    try:
        return state(plugin_id, key) == "deny"
    except Exception:
        return False


def add_send_hook(plugin_id, priority=0):
    _perm(plugin_id, "messages.send", True, "add_on_send_message_hook()")
    _send_hooks[plugin_id] = priority


def remove_send_hook(plugin_id):
    _send_hooks.pop(plugin_id, None)


def add_request_hook(plugin_id, name, match_substring, priority):
    _perm(plugin_id, "messages.read", True, "add_hook(\"%s\")" % name)
    _request_hooks.setdefault(plugin_id, {})[name] = (match_substring, priority)


def remove_request_hook(plugin_id, name):
    _request_hooks.get(plugin_id, {}).pop(name, None)


def add_menu_item(plugin_id, data):
    item_id = data.item_id or (plugin_id + ":" + uuid.uuid4().hex[:8])
    _menu_items[item_id] = (plugin_id, data)
    return item_id


def remove_menu_item(plugin_id, item_id):
    entry = _menu_items.get(item_id)
    if entry and entry[0] == plugin_id:
        del _menu_items[item_id]
        return True
    return False


def add_observer(delegate, notification_id):
    _observers.setdefault(int(notification_id), []).append(delegate)


def remove_observer(delegate, notification_id):
    bucket = _observers.get(int(notification_id), [])
    if delegate in bucket:
        bucket.remove(delegate)


def notify_file_handler_registered(plugin_id, ext):
    pass


def _clear_plugin(plugin_id):
    remove_send_hook(plugin_id)
    _request_hooks.pop(plugin_id, None)
    for item_id in [k for k, v in _menu_items.items() if v[0] == plugin_id]:
        del _menu_items[item_id]
    for bucket in _observers.values():
        for delegate in [d for d in bucket
                         if _delegate_owner(d) == plugin_id]:
            bucket.remove(delegate)


def _delegate_owner(delegate):
    try:
        return vars(delegate).get("_extera_plugin_id")
    except TypeError:
        return None



class Record:
    def __init__(self, path, meta):
        self.path = path
        self.meta = meta
        self.id = meta["id"]
        self.module = None
        self.instance = None
        self.error = None
        self.capabilities = None
        self.library = False
        self.installing = False
        self.requirements_done = False
        self.elyx = meta.get("format") == "elyx"

    def info(self):
        enabled = is_enabled(self.id)
        return {
            "id": self.id,
            "name": self.meta.get("name", self.id),
            "description": self.meta.get("description", ""),
            "author": self.meta.get("author", ""),
            "version": self.meta.get("version", ""),
            "icon": self.meta.get("icon") or "",
            "enabled": enabled,
            "safe_mode": _safe_mode,
            "trusted": is_trusted_file(self.path),
            "obfuscated": bool((self.capabilities or {}).get("obfuscation")),
            "loaded": self.instance is not None or (self.library and self.module is not None),
            "library": self.library,
            "error": self.error,
            "installing": self.installing,
            "has_settings": self._has_settings(),
            "path": self.path,
            "permissions": self.meta.get("permissions") or [],
            "permissions_declared": self.meta.get("permissions_declared", False),
            "requirements": self.meta.get("requirements") or [],
            "app_version": self.meta.get("app_version"),
            "capabilities": self.capabilities or {},
            "format": "elyx" if self.elyx else "plugin",
            "has_dex": self._has_dex(),
            "desktop": bool(self.meta.get("desktop")),
            "ported_from": self.meta.get("ported_from") or "",
            "unsupported": list(getattr(self.instance, "__dict__", {}).get("_tg_plg_unsupported", []))
            if self.instance is not None else [],
        }

    def _has_dex(self):
        cached = self.__dict__.get("_dex_cache")
        if cached is None:
            try:
                import zipfile
                if self.path and zipfile.is_zipfile(self.path):
                    with zipfile.ZipFile(self.path) as archive:
                        cached = any(name.lower().endswith(".dex") for name in archive.namelist())
                else:
                    cached = False
            except Exception:
                cached = False
            self.__dict__["_dex_cache"] = cached
        return cached

    def _has_settings(self):
        if not self.instance:
            return False
        method = type(self.instance).create_settings
        return method is not _base().BasePlugin.create_settings


def _base():
    import base_plugin
    return base_plugin


def _state_path():
    return os.path.join(SETTINGS_DIR, "_state.json")


_state_cache = [None]
_digests = {}


def _load_state():
    if _state_cache[0] is None:
        try:
            with open(_state_path(), encoding="utf-8") as f:
                _state_cache[0] = dict(json.load(f))
        except Exception:
            return {}
    return dict(_state_cache[0])


def _save_state(state):
    _state_cache[0] = dict(state)
    try:
        os.makedirs(SETTINGS_DIR, exist_ok=True)
        with open(_state_path(), "w", encoding="utf-8") as f:
            json.dump(state, f)
    except Exception as e:
        log(f"state save failed: {e}")


def is_enabled(plugin_id):
    return bool(_load_state().get(plugin_id, True))


def _set_enabled_state(plugin_id, enabled):
    state = _load_state()
    state[plugin_id] = bool(enabled)
    _save_state(state)


class _PluginModuleFinder(importlib.abc.MetaPathFinder):
    def find_spec(self, fullname, path=None, target=None):
        if path is not None or fullname in sys.modules:
            return None
        record = _records.get(fullname)
        if record is None or getattr(record, "elyx", False):
            return None
        import tg_runtime
        loader = tg_runtime.PluginLoader(
            importlib.machinery.SourceFileLoader(fullname, record.path), record.id)
        return importlib.util.spec_from_file_location(
            fullname, record.path, loader=loader)


def _install_plugin_importer():
    if not any(isinstance(f, _PluginModuleFinder) for f in sys.meta_path):
        sys.meta_path.insert(0, _PluginModuleFinder())
    if PLUGINS_DIR and PLUGINS_DIR not in sys.path:
        sys.path.append(PLUGINS_DIR)



def file_sha256(path):
    import hashlib
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _trusted_path():
    return os.path.join(SETTINGS_DIR, "_trusted.json")


def _trusted_hashes():
    global _trusted_cache
    if _trusted_cache is None:
        try:
            with open(_trusted_path(), encoding="utf-8") as f:
                _trusted_cache = set(json.load(f))
        except Exception:
            _trusted_cache = set()
    return _trusted_cache


def _add_trusted(digest):
    hashes = _trusted_hashes()
    if digest in hashes:
        return
    hashes.add(digest)
    try:
        os.makedirs(SETTINGS_DIR, exist_ok=True)
        with open(_trusted_path(), "w", encoding="utf-8") as f:
            json.dump(sorted(hashes), f)
    except Exception as e:
        log(f"trusted save failed: {e}")


def is_trusted_file(path):
    try:
        stat = os.stat(path)
        key = (stat.st_mtime_ns, stat.st_size)
        cached = _digests.get(path)
        if cached is None or cached[0] != key:
            cached = (key, file_sha256(path))
            _digests[path] = cached
        return cached[1] in _trusted_hashes()
    except Exception:
        return False


def _is_obfuscated(record):
    caps = record.capabilities
    if caps is None:
        try:
            import capability_scan
            caps = record.capabilities = capability_scan.scan(record.path)
        except Exception:
            caps = record.capabilities = {}
    return bool(caps.get("obfuscation"))


def _blocked_reason(record):
    if _is_obfuscated(record):
        return "OBFUSCATED"
    if not _unknown_allowed and not is_trusted_file(record.path):
        return "UNKNOWN_SOURCE"
    return None


def _instantiate(record):
    base = _base()
    if record.elyx:
        import tg_elyx
        module = tg_elyx.load(record, sys.modules[__name__])
    else:
        module = importlib.import_module(record.id)
    record.module = module
    plugin_class = None
    for value in list(module.__dict__.values()):
        if (isinstance(value, type)
                and issubclass(value, base.BasePlugin)
                and value is not base.BasePlugin
                and value.__module__ == module.__name__):
            plugin_class = value
    if plugin_class is None:
        record.library = True
        return
    instance = plugin_class()
    instance._extera_attach(record.id)
    instance.name = record.meta.get("name", record.id)
    for key in ("version", "author", "description", "icon"):
        if key not in instance.__dict__ and not hasattr(type(instance), key):
            setattr(instance, key, record.meta.get(key) or "")
    record.instance = instance


_HOST_CALL = {}


def _engine_hooked(name):
    try:
        import tg_android
        import tg_java
        return tg_java.has_shim_hooks(tg_android.PythonPluginsEngine, name)
    except Exception:
        return False


def _activate(record):
    if record.instance is None and not record.library and _engine_hooked("loadPlugin"):
        import tg_android
        tg_android.PythonPluginsEngine.loadPlugin(record.id, record.path)
        return
    _activate_core(record)


_loading_threads = set()


def _activate_core(record):
    ident = threading.get_ident()
    fresh = ident not in _loading_threads
    _loading_threads.add(ident)
    try:
        _activate_core_inner(record)
    finally:
        if fresh:
            _loading_threads.discard(ident)


def _activate_core_inner(record):
    if record.instance is not None and record.instance.__dict__.get("initialized"):
        return
    record.error = None
    blocked = _blocked_reason(record)
    if blocked:
        record.error = blocked
        log(f"plugin {record.id} blocked: {blocked}")
        return
    try:
        if record.instance is None and not record.library:
            import requirements_installer
            requirements = record.meta.get("requirements") or []
            if not record.requirements_done and requirements_installer.missing(requirements):
                _install_requirements(record, requirements)
                return
            _instantiate(record)
        if record.library:
            log(f"plugin library {record.id} loaded")
            return
        if record.instance is None:
            raise RuntimeError("No BasePlugin subclass found")
        with _plugin_context(record.id):
            record.instance.on_plugin_load()
        record.instance.__dict__["initialized"] = True
        log(f"plugin {record.id} loaded")
        if record.instance.__dict__.get("_tg_plg_virtual_app_create"):
            _fire_app_create(record)
    except Exception as e:
        record.error = traceback.format_exc(limit=6)
        library = getattr(e, "name", None) if isinstance(e, ModuleNotFoundError) else None
        if library and library.split(".")[0] in _LIBRARIES:
            record.error += "\n" + _library_text(library.split(".")[0])
        record.instance = None
        _clear_plugin(record.id)
        log(f"plugin {record.id} failed:\n{record.error}")


_LIBRARIES = {"zwylib": "ZwyLib", "cactuslib": "CactusLib", "plugins_manager": "Plugins Manager"}


def _library_text(name):
    try:
        import tg_java
        russian = tg_java.language().startswith("ru")
    except Exception:
        russian = False
    title = _LIBRARIES.get(name, name)
    return ("Требуется плагин-библиотека %s: установите её из канала плагинов." % title) if russian \
        else ("Requires the library plugin %s: install it from the plugins channel." % title)


def _install_requirements(record, requirements):
    if record.installing:
        return
    record.installing = True
    log(f"plugin {record.id} installing requirements: {', '.join(map(str, requirements))}")

    def work():
        import requirements_installer
        try:
            problems = requirements_installer.ensure(requirements)
        except Exception as e:
            problems = [repr(e)]

        def finish():
            record.installing = False
            record.requirements_done = True
            for problem in problems:
                log(f"plugin {record.id} requirement failed: {problem}")
            if _records.get(record.id) is record and is_enabled(record.id) and not _safe_mode:
                _activate(record)
            try:
                _extera.plugins_changed()
            except Exception:
                pass

        _extera.run_on_main(finish, 0)

    threading.Thread(target=work, name="tgplg-requirements", daemon=True).start()


def _deactivate(record):
    if record.instance is not None and _engine_hooked("unloadPlugin"):
        import tg_android
        tg_android.PythonPluginsEngine.unloadPlugin(record.id)
        if record.instance is not None:
            return
    _deactivate_core(record)


def _deactivate_core(record):
    if record.instance is not None:
        instance = record.instance
        try:
            with _plugin_context(record.id):
                instance.on_plugin_unload()
        except Exception:
            log(f"plugin {record.id} unload failed:\n{traceback.format_exc(limit=4)}")
        try:
            with _plugin_context(record.id):
                instance._extera_cleanup_resources()
        except Exception:
            log(f"plugin {record.id} cleanup failed:\n{traceback.format_exc(limit=4)}")
        instance.__dict__["initialized"] = False
    _clear_plugin(record.id)
    record.instance = None
    record.module = None
    if record.elyx:
        import tg_elyx
        tg_elyx.unload(record.id)
    sys.modules.pop(record.id, None)
    sys.modules.pop("plugin_" + record.id, None)


def load_all():
    import tg_elyx
    for name in sorted(os.listdir(PLUGINS_DIR)) if os.path.isdir(PLUGINS_DIR) else []:
        if not name.lower().endswith(".plugin") and not tg_elyx.is_elyx(name):
            continue
        path = os.path.join(PLUGINS_DIR, name)
        try:
            meta = read_metadata(path)
        except Exception as e:
            log(f"bad plugin file {name}: {e}")
            continue
        record = Record(path, meta)
        _records[record.id] = record
    seed = globals().get("_tg_plg_query")
    if seed is not None:
        try:
            seed("seed_declared", "\n".join(r.id for r in _records.values() if r.meta.get("permissions")),
                 None, None, None)
        except Exception as e:
            log(f"permission seed failed: {e}")
    _install_plugin_importer()
    for record in list(_records.values()):
        if is_enabled(record.id) and not _safe_mode:
            _activate(record)



def _entity_to_wire(entity):
    if isinstance(entity, dict):
        return entity
    if isinstance(entity, (list, tuple)) and len(entity) >= 3:
        kind, offset, length = entity[0], int(entity[1]), int(entity[2])
        data = entity[3] if len(entity) > 3 else ""
        wire = {"type": kind, "offset": offset, "length": length}
        if kind in ("url", "text_link"):
            wire["url"] = data
        elif kind == "pre":
            wire["language"] = data
        elif kind in ("custom_emoji",):
            try:
                wire["document_id"] = int(data)
            except Exception:
                pass
        return wire
    to_tlrpc = getattr(entity, "to_tlrpc_object", None)
    if callable(to_tlrpc):
        try:
            return to_tlrpc()
        except Exception:
            return None
    return None


def _params_text(params):
    message = getattr(params, "message", None)
    if message is None:
        caption = getattr(params, "caption", None)
        if caption:
            return str(caption)
        return ""
    return str(message)


def _send_hook(args):
    base = _base()
    import client_utils
    params = _compat.SendMessageParams(
        args.get("peer"), args.get("text", ""), args.get("reply_to", 0))
    ordered = sorted(_send_hooks.items(), key=lambda x: -x[1])
    modified = False
    for plugin_id, _ in ordered:
        record = _records.get(plugin_id)
        if not record or not record.instance or not _perm(plugin_id, "messages.send", True,
                                                           "on_send_message_hook()"):
            continue
        try:
            with client_utils.hook_scope(args.get("account", 0)):
                with _plugin_context(plugin_id):
                    result = record.instance.on_send_message_hook(
                        args.get("account", 0), params)
        except Exception:
            log(f"[{plugin_id}] send hook failed:\n{traceback.format_exc(limit=4)}")
            continue
        virtual = list(record.instance.__dict__.get("_tg_plg_virtual_send") or ())
        for handler in virtual:
            before_text = _params_text(params)
            before_entities = list(getattr(params, "entities", None) or [])
            param = base.VirtualParam([params], _controller("SendMessagesHelper", int(args.get("account", 0) or 0)),
                                      _compat.Missing("SendMessagesHelper.sendMessage"))
            try:
                with client_utils.hook_scope(args.get("account", 0)):
                    with _plugin_context(plugin_id):
                        replace = getattr(handler, "replace_hooked_method", None)
                        before = getattr(handler, "before_hooked_method", None)
                        if callable(replace):
                            replace(param)
                            param.returnEarly = True
                        elif callable(before):
                            before(param)
            except Exception:
                log(f"[{plugin_id}] send hook failed:\n{traceback.format_exc(limit=4)}")
                continue
            if param.returnEarly:
                return {"strategy": "cancel"}
            if param.args and param.args[0] is not params and param.args[0] is not None:
                params = param.args[0]
                modified = True
            if _params_text(params) != before_text or list(getattr(params, "entities", None) or []) != before_entities:
                modified = True
        if result is None:
            continue
        strategy = getattr(result, "strategy", base.HookStrategy.DEFAULT)
        if getattr(result, "params", None) is not None:
            params = result.params
        if strategy == base.HookStrategy.CANCEL:
            return {"strategy": "cancel"}
        if strategy in (base.HookStrategy.MODIFY, base.HookStrategy.MODIFY_FINAL):
            modified = True
            if strategy == base.HookStrategy.MODIFY_FINAL:
                break
    if not modified:
        return {"strategy": "default"}
    entities = getattr(params, "entities", None) or []
    wire = [e for e in (_entity_to_wire(entity) for entity in entities) if e]
    result = {"strategy": "modify", "text": _params_text(params), "entities": wire}
    if getattr(params, "replyQuote", None):
        result["quote"] = True
    return result


def _settings_fill_items(record):
    if not any(r.instance and r.instance.__dict__.get("_tg_plg_virtual_settings_fill") for r in _records.values()):
        return []
    import tg_android
    import tg_java
    import tg_java_more2
    import ui.settings as settings
    values = tg_java.ArrayList()
    activity = tg_java_more2.PluginSettingsActivity(tg_android.Plugin(record))
    _run_virtual("settings_fill", activity, "PluginSettingsActivity.fillItems", [values, None])
    out = []
    for value in list(values):
        if isinstance(value, settings.Custom):
            out.append(value)
        elif hasattr(value, "viewType"):
            listener = value.__dict__.get("onClickListener") or value.__dict__.get("clickCallback")
            out.append(settings.Custom(item=value, on_click=getattr(listener, "onClick", listener)))
    return out


def _setting_view(item):
    import tg_misc
    uitem = getattr(item, "item", None)
    view = tg_misc.TextCheckCell2(None)
    if uitem is not None:
        import ui.settings as settings
        view.setText(settings.uitem_text(uitem))
        view.setChecked(bool(getattr(uitem, "checked", False)))
        if "collapsed" in uitem.__dict__:
            view.setCollapsed(uitem.__dict__["collapsed"])
    return view


def _settings_items(plugin_id):
    record = _records.get(plugin_id)
    if not record or not record.instance:
        return []
    import ui.settings as settings
    try:
        with _plugin_context(plugin_id):
            items = record.instance.create_settings() or []
    except Exception:
        log(f"[{plugin_id}] create_settings failed:\n{traceback.format_exc(limit=4)}")
        return []
    items = list(items) + _settings_fill_items(record)
    settings.register_items(plugin_id, items)
    result = []
    for index, item in enumerate(items):
        data = settings.describe(item, index)
        if data is None:
            continue
        if "key" in data and data["key"]:
            data["value"] = get_setting(plugin_id, data["key"], data.get("default"))
        result.append(data)
    return result


_MENU_TYPE_ALIASES = {
    "message_context_menu": "MESSAGE_CONTEXT_MENU",
    "drawer_menu": "DRAWER_MENU",
    "main_menu": "MAIN_MENU",
    "chat_action_menu": "CHAT_ACTION_MENU",
    "profile_action_menu": "PROFILE_ACTION_MENU",
}


_settings_uitems = {}


def _settings_activity_items():
    import tg_java
    import tg_java_more2
    uitem = tg_java_more2.UItem
    seed = [uitem("button", -1, 0, "TriangleGram")]
    items = tg_java.ArrayList(list(seed))
    cls = tg_java._CLASSES.get("org.telegram.ui.SettingsActivity")
    activity = cls() if cls is not None else None
    _run_virtual("settings_main", activity, "SettingsActivity.fillItems", [items, None])
    _settings_uitems.clear()
    result = []
    for index, item in enumerate(list(items)):
        if any(item is entry for entry in seed):
            continue
        text = getattr(item, "text", None)
        if not text:
            continue
        key = "settings_item:%d:%d" % (index, int(getattr(item, "id", 0) or 0))
        _settings_uitems[key] = (activity, item, index)
        result.append({"id": key, "text": str(text), "subtext": "", "priority": 0})
    return result


def _settings_item_click(key):
    import android_views
    entry = _settings_uitems.get(key)
    if entry is None:
        return False
    activity, item, index = entry
    _run_virtual("settings_main_click", activity, "SettingsActivity.onClick",
                 [item, android_views.View(None), index, 0.0, 0.0])
    return True


def _menu_list(args):
    wanted = args.get("type")
    wanted = _MENU_TYPE_ALIASES.get(str(wanted).lower(), str(wanted).upper())
    result = []
    if wanted == "DRAWER_MENU":
        try:
            result.extend(_settings_activity_items())
        except Exception:
            log(f"settings items failed:\n{traceback.format_exc(limit=4)}")
    for item_id, (plugin_id, data) in _menu_items.items():
        record = _records.get(plugin_id)
        if not record or not record.instance:
            continue
        menu_type = str(getattr(data.menu_type, "value", data.menu_type))
        if menu_type.upper() != wanted:
            continue
        if callable(data.text):
            with _plugin_context(plugin_id):
                text = data.text()
        else:
            text = data.text
        result.append({"id": item_id, "text": str(text),
                       "subtext": str(data.subtext or ""),
                       "priority": data.priority})
    result.sort(key=lambda x: -x["priority"])
    return result


def _menu_click(args):
    if str(args.get("id") or "").startswith("settings_item:"):
        return _settings_item_click(str(args.get("id")))
    entry = _menu_items.get(args.get("id"))
    if not entry:
        return False
    plugin_id, data = entry
    record = _records.get(plugin_id)
    if not record or not record.instance:
        return False
    context = dict(args.get("context") or {})
    context.setdefault("account", 0)
    context.setdefault("dialog_id", context.get("peer"))
    try:
        import _compat
        import tg_java
        import tgnet_bridge
        context.setdefault("context", _compat._LaunchActivity.instance)
        dialog = int(context.get("dialog_id") or 0)
        if dialog > 0:
            user = tgnet_bridge.get_user(dialog)
            if user is not None:
                context.setdefault("user", user)
                context.setdefault("userId", int(user.id))
        elif dialog < 0:
            chat = tgnet_bridge.get_chat(dialog)
            if chat is not None:
                context.setdefault("chat", chat)
                context.setdefault("chatId", int(chat.id))
        if context.get("message_id"):
            context.setdefault("message", tg_java.message_object({
                "id": int(context.get("message_id")), "dialog_id": dialog,
                "text": context.get("message_text") or ""}, int(context.get("account") or 0)))
    except Exception:
        log(f"menu context failed:\n{traceback.format_exc(limit=3)}")
    try:
        with _plugin_context(plugin_id):
            record.instance._extera_dispatch_menu_click(args.get("id"), context)
    except Exception:
        log(f"[{plugin_id}] menu click failed:\n{traceback.format_exc(limit=4)}")
    return True


def _matching_request_plugins(name):
    matches = []
    for plugin_id, hooks in _request_hooks.items():
        if not _perm(plugin_id, "messages.read", True, "add_hook(\"%s\")" % name):
            continue
        best = None
        for hook_name, (match_substring, priority) in hooks.items():
            if hook_name == name or (match_substring and hook_name in name):
                if best is None or priority > best[1]:
                    best = (hook_name, priority, match_substring)
        if best is not None:
            matches.append((best[1], plugin_id))
    matches.sort(key=lambda x: -x[0])
    return [plugin_id for _, plugin_id in matches]


_screen_state = {"chat": 0}


def _run_virtual(kind, this, name, args=(), original=None, account=0, records=None):
    import client_utils
    import tg_xposed
    import _compat
    base = _base()
    entries = []
    adapted = {}
    for record in records if records is not None else list(_records.values()):
        if not record.instance:
            continue
        handlers = list(record.instance.__dict__.get("_tg_plg_virtual_" + kind) or ())
        if not handlers or not _perm(record.id, "hooks", True, "hook_method(%s)" % (name,)):
            continue
        for handler in handlers:
            entry = {"plugin": record.id, "handler": handler,
                     "priority": getattr(handler, "priority", 50) if isinstance(
                         getattr(handler, "priority", 50), int) else 50}
            key = getattr(handler, "_tg_plg_key", None)
            adapter = base._VIRTUAL_THIS.get(key) if key is not None else None
            if adapter is not None:
                adapted.setdefault(key, []).append(entry)
            else:
                entries.append(entry)
    param = base.VirtualParam(list(args), this, _compat.Missing(name))
    if not entries and not adapted:
        return param, False
    with client_utils.hook_scope(account):
        if entries:
            try:
                tg_xposed.run(entries, param, original or (lambda p: None))
            except Exception:
                log(f"{name} hook failed: {traceback.format_exc(limit=4)}")
        for key, group in adapted.items():
            try:
                adapted_value = base._VIRTUAL_THIS[key](this, list(param.args))
                target_this, target_args = adapted_value[0], adapted_value[1]
                default = adapted_value[2] if len(adapted_value) > 2 else None
                sub = base.VirtualParam(target_args, target_this, _compat.Missing(key[0] + "." + key[1]))
                tg_xposed.run(group, sub, lambda p, value=default: value)
                if sub.returnEarly:
                    param.returnEarly = True
            except Exception:
                log(f"{key[0]}.{key[1]} hook failed: {traceback.format_exc(limit=4)}")
    return param, bool(param.returnEarly)


def _virtual_screen(kind, fragment, name, args=()):
    _run_virtual(kind, fragment, name, args)


def _fire_app_create(record):
    import _compat
    _run_virtual("app_create", _compat._LaunchActivity.instance, "LaunchActivity.onCreate", [None],
                 records=[record])


def sync_ui_hooks(exclude=None):
    base = _base()
    kinds = set()
    for record in list(_records.values()):
        if not record.instance or record.id == exclude:
            continue
        for kind, target in base._HOST_KINDS.items():
            if record.instance.__dict__.get("_tg_plg_virtual_" + kind):
                kinds.add(target)
    try:
        _extera.set_ui_hooks(json.dumps(sorted(kinds)))
    except Exception:
        pass
    sync_emulated_hooks(exclude=exclude)


_UI_ACTION_KINDS = (
    "ui_action_send", "ui_action_sticker", "ui_action_voice", "ui_action_voice_stop",
    "ui_action_round", "ui_action_round_send", "attach_menu", "ui_action_files",
    "ui_action_location", "ui_action_emoji", "ui_action_scheduled", "ui_action_search",
    "reply", "ui_action_bot_commands", "ui_action_bot_button", "ui_action_edit",
    "ui_action_pinned", "ui_action_reaction", "ui_action_reaction_bubble",
    "ui_action_select_reaction", "ui_action_exit", "ui_action_exit_bool",
)

_active_scroll_listener = None
_media_glow_draw_pending = False


class _OriginMultiSelectListener:
    _java_name = "org.telegram.ui.ChatActivity$MultiSelectListener"

    def __init__(self):
        self.last_dy = 0

    def scrollBy(self, dy):
        self.last_dy = int(dy)

    def limitReached(self):
        return False

    def getClass(self):
        import tg_java
        return tg_java.JavaClassInfo(self._java_name, type(self))


class _ChatListRecyclerViewProxy:
    _java_name = "org.telegram.ui.ChatActivity$ChatListRecyclerView"

    def getClass(self):
        import tg_java
        return tg_java.JavaClassInfo(self._java_name, type(self))


class _PositionedViewProxy:
    def __init__(self, x, y, w=36, h=36):
        self._x = int(x)
        self._y = int(y)
        self._w = int(w)
        self._h = int(h)

    def getWidth(self):
        return self._w

    def getHeight(self):
        return self._h

    def getLocationOnScreen(self, out=None):
        x = self._x - self._w // 2
        y = self._y - self._h // 2
        if out is not None:
            try:
                out[0] = x
                out[1] = y
            except Exception:
                pass
            return out
        return [x, y]

    def isShown(self):
        return True

    def getVisibility(self):
        return 0

    def getSendButton(self):
        return self

    def getAttachButton(self):
        return self

    def getEmojiButton(self):
        return self

    def getParentFragment(self):
        return None


def _virtual_handlers_for(kind, exclude=None):
    items = []
    for record in list(_records.values()):
        if not record.instance or record.id == exclude:
            continue
        hooks = record.instance.__dict__.get("_tg_plg_virtual_" + kind) or ()
        for h in hooks:
            items.append((record.id, record.instance, h))
    return items


def _has_virtual(kind, exclude=None):
    return bool(_virtual_handlers_for(kind, exclude=exclude))


def sync_emulated_hooks(exclude=None):
    global _active_scroll_listener
    _active_scroll_listener = None
    unlimited = False
    fast_select = False
    for plugin_id, instance, handler in _virtual_handlers_for("multiselect_start", exclude=exclude):
        if plugin_id == "unlimited_select" or instance.__dict__.get("_tg_plg_virtual_select_message"):
            unlimited = True
        try:
            origin = _OriginMultiSelectListener()
            proxy_view = _ChatListRecyclerViewProxy()
            param = _base().MethodHookParam("startMultiselect", proxy_view, [0, False, origin])
            before = getattr(handler, "before_hooked_method", None)
            if callable(before):
                with _plugin_context(plugin_id):
                    before(param)
            if param.args and len(param.args) >= 3 and param.args[2] is not origin and hasattr(param.args[2], "scrollBy"):
                fast_select = True
            if instance.__dict__.get("_tg_plg_virtual_select_limit"):
                unlimited = True
        except Exception:
            pass
    if not unlimited and _has_virtual("select_limit", exclude=exclude):
        unlimited = True

    media_glow = _has_virtual("media_glow_draw", exclude=exclude) or _has_virtual("media_glow_index", exclude=exclude)
    ui_actions = any(_has_virtual(k, exclude=exclude) for k in _UI_ACTION_KINDS)

    flags_fn = getattr(_extera, "set_hook_flags", None)
    if flags_fn is not None:
        try:
            flags_fn(1 if unlimited else 0, 1 if fast_select else 0, 1 if media_glow else 0, 1 if ui_actions else 0)
        except Exception:
            pass

    motion_fn = getattr(_extera, "set_motion_config", None)
    if motion_fn is not None:
        motion_inst = None
        for _, inst, _ in _virtual_handlers_for("message_motion_add", exclude=exclude):
            motion_inst = inst
            break
        if motion_inst is None:
            for _, inst, _ in _virtual_handlers_for("message_motion_open", exclude=exclude):
                motion_inst = inst
                break
        if motion_inst is not None:
            try:
                in_style = int(motion_inst.get_setting("in_style", 1))
                in_speed = int(motion_inst.get_setting("in_speed", 1))
                out_style = int(motion_inst.get_setting("out_style", 1))
                out_speed = int(motion_inst.get_setting("out_speed", 1))
                scroll_style = int(motion_inst.get_setting("scroll_style", 2))
                scroll_speed = int(motion_inst.get_setting("scroll_speed", 0))
                cascade = 1 if bool(motion_inst.get_setting("cascade", True)) else 0
                enabled = 1 if (in_style or out_style or scroll_style) else 0
                motion_fn(enabled, in_style, in_speed, out_style, out_speed, scroll_style, scroll_speed, cascade)
            except Exception:
                motion_fn(0, 0, 1, 0, 1, 0, 1, 1)
        else:
            try:
                motion_fn(0, 0, 1, 0, 1, 0, 1, 1)
            except Exception:
                pass


def _scale_select_scroll(args):
    global _active_scroll_listener
    delta = int(args.get("delta") or 0)
    if delta == 0:
        return 0
    handlers = _virtual_handlers_for("multiselect_start")
    if not handlers:
        return delta
    if _active_scroll_listener is None:
        origin = _OriginMultiSelectListener()
        proxy_view = _ChatListRecyclerViewProxy()
        listener = origin
        for plugin_id, _, handler in handlers:
            try:
                param = _base().MethodHookParam("startMultiselect", proxy_view, [0, False, listener])
                before = getattr(handler, "before_hooked_method", None)
                if callable(before):
                    with _plugin_context(plugin_id):
                        before(param)
                if param.args and len(param.args) >= 3 and param.args[2] is not None:
                    listener = param.args[2]
            except Exception:
                pass
        _active_scroll_listener = (origin, listener)
    origin, listener = _active_scroll_listener
    origin.last_dy = delta
    try:
        listener.scrollBy(delta)
        return int(origin.last_dy)
    except Exception:
        return delta


def _reset_select_scroll(args):
    global _active_scroll_listener
    _active_scroll_listener = None
    return True


def _media_glow_draw_now():
    global _media_glow_draw_pending
    _media_glow_draw_pending = False
    handlers = _virtual_handlers_for("media_glow_draw")
    if not handlers:
        return
    import android_views
    import tg_java_more2
    viewer = tg_java_more2.PhotoViewer.getInstance()
    vw = max(1, int(getattr(viewer, "_view_w", 1280) or 1280))
    vh = max(1, int(getattr(viewer, "_view_h", 800) or 800))
    canvas = android_views.Canvas(None, width=vw, height=vh)
    param = _base().MethodHookParam("onDraw", viewer, [canvas])
    for plugin_id, _, handler in handlers:
        try:
            with _plugin_context(plugin_id):
                before = getattr(handler, "before_hooked_method", None)
                if callable(before):
                    before(param)
                after = getattr(handler, "after_hooked_method", None)
                if callable(after):
                    after(param)
        except Exception:
            log(f"[{plugin_id}] media_glow onDraw failed:\n{traceback.format_exc(limit=4)}")
    frame_fn = getattr(_extera, "views_media_glow_frame", None)
    if frame_fn is not None:
        try:
            frame_fn(vw, vh, json.dumps(canvas._ops, ensure_ascii=False, separators=(",", ":")))
        except Exception:
            pass


def request_media_glow_draw():
    global _media_glow_draw_pending
    if _media_glow_draw_pending or not _has_virtual("media_glow_draw"):
        return
    _media_glow_draw_pending = True
    try:
        _extera.run_on_main(_media_glow_draw_now, 16)
    except Exception:
        _media_glow_draw_pending = False


def _media_viewer_image(args):
    import android_views
    import tg_java_more2
    viewer = tg_java_more2.PhotoViewer.getInstance()
    bmp_id = int(args.get("bitmap_id") or 0)
    w = max(1, int(args.get("width") or 1))
    h = max(1, int(args.get("height") or 1))
    is_video = bool(args.get("is_video"))
    viewer._view_w = max(1, int(args.get("view_w") or 1280))
    viewer._view_h = max(1, int(args.get("view_h") or 800))
    viewer.isCurrentVideo = is_video
    viewer.videoSizeSet = is_video
    viewer.textureUploaded = is_video
    old_bmp = viewer.centerImage.getBitmap()
    new_bmp = android_views.Bitmap._from_native(bmp_id, w, h)
    viewer.centerImage.setImageBitmap(new_bmp)
    if old_bmp is not None and old_bmp is not new_bmp:
        try:
            old_bmp.recycle()
        except Exception:
            pass
    param = _base().MethodHookParam("setImageIndex", viewer, [0, False, False])
    for plugin_id, _, handler in _virtual_handlers_for("media_glow_index"):
        try:
            with _plugin_context(plugin_id):
                before = getattr(handler, "before_hooked_method", None)
                if callable(before):
                    before(param)
                after = getattr(handler, "after_hooked_method", None)
                if callable(after):
                    after(param)
        except Exception:
            log(f"[{plugin_id}] media_glow setImageIndex failed:\n{traceback.format_exc(limit=4)}")
    return True


def _media_viewer_close(args):
    import tg_java_more2
    viewer = tg_java_more2.PhotoViewer.getInstance()
    old_bmp = viewer.centerImage.getBitmap()
    viewer.centerImage.setImageBitmap(None)
    if old_bmp is not None:
        try:
            old_bmp.recycle()
        except Exception:
            pass
    param = _base().MethodHookParam("closePhoto", viewer, [True, False])
    for plugin_id, _, handler in _virtual_handlers_for("media_glow_close"):
        try:
            with _plugin_context(plugin_id):
                before = getattr(handler, "before_hooked_method", None)
                if callable(before):
                    before(param)
                after = getattr(handler, "after_hooked_method", None)
                if callable(after):
                    after(param)
        except Exception:
            log(f"[{plugin_id}] media_glow closePhoto failed:\n{traceback.format_exc(limit=4)}")
    clear_fn = getattr(_extera, "views_media_glow_clear", None)
    if clear_fn is not None:
        try:
            clear_fn()
        except Exception:
            pass
    return True


def _ui_action(args):
    action = str(args.get("action") or "")
    x = float(args.get("x") or 0.0)
    y = float(args.get("y") or 0.0)
    view = _PositionedViewProxy(x, y)
    action_map = {
        "send": ("ui_action_send", "sendMessageInternal", view, [None, None, None, None, None]),
        "sticker": ("ui_action_sticker", "sendSticker", None, [None] * 18),
        "voice": ("ui_action_voice", "startRecording", None, [None] * 11),
        "round": ("ui_action_round", "showCamera", view, [True]),
        "attach": ("attach_menu", "openAttachMenu", view, []),
        "reply": ("reply", "setReplyingMessageObject", view, [object(), None, None]),
        "edit": ("ui_action_edit", "setEditingMessageObject", view, [object(), None, None]),
        "search": ("ui_action_search", "openSearchWithText", view, [""]),
        "pinned": ("ui_action_pinned", "openPinnedMessagesList", view, [0]),
        "reaction": ("ui_action_reaction", "didPressReaction", view, [view, None, None, x, y]),
        "exit": ("ui_action_exit", "finishFragment", view, []),
    }
    spec = action_map.get(action)
    if spec is None:
        return False
    kind, method_name, this_obj, call_args = spec
    handlers = _virtual_handlers_for(kind)
    if not handlers:
        return False
    param = _base().MethodHookParam(method_name, this_obj, list(call_args))
    for plugin_id, _, handler in handlers:
        try:
            with _plugin_context(plugin_id):
                before = getattr(handler, "before_hooked_method", None)
                if callable(before):
                    before(param)
                after = getattr(handler, "after_hooked_method", None)
                if callable(after):
                    after(param)
        except Exception:
            log(f"[{plugin_id}] ui_action {action} failed:\n{traceback.format_exc(limit=4)}")
    return True


_overlay_pending = False
_overlay_gen = 0
_overlay_width = 1280
_overlay_height = 800
_overlay_in_tick = False
_overlay_requested_ms = None


class _DesktopLayoutProxy:
    _java_name = "org.telegram.ui.ActionBar.DrawerLayoutContainer"

    def getWidth(self):
        return _overlay_width

    def getHeight(self):
        return _overlay_height

    def willNotDraw(self):
        return False

    def setWillNotDraw(self, value):
        return None

    def getVisibility(self):
        return 0

    def isShown(self):
        return True

    def getAlpha(self):
        return 1.0

    def getChildCount(self):
        return 0

    def getChildAt(self, index):
        return None

    def getParent(self):
        return None

    def getLocationOnScreen(self, arr):
        try:
            arr[0] = 0
            arr[1] = 0
        except Exception:
            pass

    def getLocationInWindow(self, arr):
        self.getLocationOnScreen(arr)

    def invalidate(self, *args):
        _request_overlay_frame(33)

    def postInvalidate(self, *args):
        _request_overlay_frame(33)

    def postInvalidateDelayed(self, delay_ms=33, *args):
        try:
            ms = int(delay_ms)
        except Exception:
            ms = 33
        _request_overlay_frame(max(33, min(ms, 2000)))

    def post(self, runnable):
        fn = getattr(runnable, "run", runnable)
        if callable(fn):
            try:
                _extera.run_on_main(fn, 0)
            except Exception:
                pass
        return True

    def getClass(self):
        import tg_java
        return tg_java.JavaClassInfo(type(self))


_overlay_layout = _DesktopLayoutProxy()


def _request_overlay_frame(delay_ms=33):
    global _overlay_requested_ms
    ms = max(33, min(int(delay_ms or 33), 2000))
    if _overlay_in_tick:
        if _overlay_requested_ms is None or ms < _overlay_requested_ms:
            _overlay_requested_ms = ms
        return
    _schedule_overlay_tick(ms)


def _overlay_handlers(exclude=None):
    items = []
    for record in list(_records.values()):
        if not record.instance or record.id == exclude:
            continue
        hooks = record.instance.__dict__.get("_tg_plg_virtual_overlay_draw") or ()
        for h in hooks:
            items.append((record.id, h))
    return items


def _schedule_overlay_tick(delay_ms=33):
    global _overlay_pending
    if _overlay_pending:
        return
    if not _overlay_handlers():
        return
    gen = _overlay_gen
    _overlay_pending = True
    try:
        _extera.run_on_main(lambda: _overlay_tick(gen), int(max(16, delay_ms)))
    except Exception:
        _overlay_pending = False


def _overlay_tick(gen):
    global _overlay_pending, _overlay_width, _overlay_height, _overlay_in_tick, _overlay_requested_ms
    _overlay_pending = False
    if gen != _overlay_gen:
        return
    handlers = _overlay_handlers()
    if not handlers:
        try:
            _extera.views_overlay_clear()
        except Exception:
            pass
        return
    try:
        info_fn = getattr(_extera, "views_overlay_info", None)
        if info_fn is not None:
            info = json.loads(info_fn())
            w = int(info.get("w") or 0)
            h = int(info.get("h") or 0)
            if w > 10 and h > 10:
                _overlay_width = w
                _overlay_height = h
            else:
                _schedule_overlay_tick(250)
                return
    except Exception:
        pass
    import android_views
    base = _base()
    canvas = android_views.Canvas(None)
    param = base.MethodHookParam("dispatchDraw", _overlay_layout, [canvas])
    _overlay_requested_ms = None
    _overlay_in_tick = True
    try:
        for plugin_id, handler in handlers:
            try:
                with _plugin_context(plugin_id):
                    before = getattr(handler, "before_hooked_method", None)
                    if callable(before):
                        before(param)
                    after = getattr(handler, "after_hooked_method", None)
                    if callable(after):
                        after(param)
            except Exception:
                log(f"[{plugin_id}] overlay dispatchDraw failed:\n{traceback.format_exc(limit=4)}")
    finally:
        _overlay_in_tick = False
    try:
        frame_fn = getattr(_extera, "views_overlay_frame", None)
        if frame_fn is not None:
            frame_fn(json.dumps(canvas._ops, ensure_ascii=False, separators=(",", ":")))
    except Exception:
        pass
    next_ms = _overlay_requested_ms
    if next_ms is None and canvas._ops:
        next_ms = 33
    if next_ms is not None:
        _schedule_overlay_tick(next_ms)


def sync_overlay_draw(exclude=None):
    global _overlay_gen, _overlay_pending
    handlers = _overlay_handlers(exclude=exclude)
    if not handlers:
        _overlay_gen += 1
        _overlay_pending = False
        try:
            clear_fn = getattr(_extera, "views_overlay_clear", None)
            if clear_fn is not None:
                clear_fn()
        except Exception:
            pass
        return
    _schedule_overlay_tick(32)


def kick_overlay_draw():
    if _overlay_handlers():
        _schedule_overlay_tick(25)


class _SubtitleView:
    def __init__(self, owner, field):
        self._owner = owner
        self._field = field

    def setText(self, text, *args):
        setattr(self._owner, self._field, str(text))

    def getText(self):
        return getattr(self._owner, self._field)


class _ChatAvatarContainer:
    _java_name = "org.telegram.ui.Components.ChatAvatarContainer"

    def __init__(self, dialog_id, subtitle):
        import tgnet_bridge
        self.dialog_id = dialog_id
        self.subtitle = subtitle
        self.title = None
        self.fragment = tgnet_bridge.ChatActivity(dialog_id)

    def setSubtitle(self, text, *args):
        self.subtitle = str(text)

    def setTitle(self, text, *args):
        self.title = str(text)

    def getSubtitleTextView(self):
        return _SubtitleView(self, "subtitle")

    def getTitleTextView(self):
        return _SubtitleView(self, "title")

    def getLastSubtitle(self):
        return self.subtitle

    def getChatActivity(self):
        return self.fragment

    def getDialogId(self):
        return self.dialog_id


class _ChatMessageCell:
    _java_name = "org.telegram.ui.Cells.ChatMessageCell"

    def __init__(self, message):
        self.message = message

    def getMessageObject(self):
        return self.message

    def getPrimaryMessageObject(self):
        return self.message

    def setMessageObject(self, message, *args):
        self.message = message


def _ui_hook(args):
    import tg_java
    kind = str(args.get("kind") or "")
    text = str(args.get("text") or "")
    if kind == "message_text":
        data = dict(args.get("message") or {})
        data.setdefault("text", text)
        message = tg_java.message_object(data, 0)
        cell = _ChatMessageCell(message)
        _run_virtual("message_text", cell, "ChatMessageCell.setMessageObject", [message, None, False, False])
        shown = str(message.messageText) if message.messageText is not None else text
        if shown == text:
            shown = str(getattr(message.messageOwner, "message", text) or "")
        return shown if shown != text else None
    if kind == "chat_subtitle":
        container = _ChatAvatarContainer(int(args.get("dialog_id") or 0), text)
        param, _ = _run_virtual("chat_subtitle_set", container, "ChatAvatarContainer.setSubtitle", [text])
        if param.args and str(param.args[0]) != text and container.subtitle == text:
            container.subtitle = str(param.args[0])
        _run_virtual("chat_subtitle", container, "ChatAvatarContainer.updateSubtitle", [False])
        return container.subtitle if container.subtitle != text else None
    if kind == "dialog_name":
        return _dialog_name(int(args.get("dialog_id") or 0), text)
    if kind == "chat_title":
        container = _ChatAvatarContainer(int(args.get("dialog_id") or 0), None)
        container.title = text
        param, _ = _run_virtual("chat_title", container, "ChatAvatarContainer.setTitle", [text])
        if param.args and str(param.args[0]) != text and container.title == text:
            container.title = str(param.args[0])
        return container.title if container.title and container.title != text else None
    if kind == "copy_text":
        import tgnet_bridge
        data = dict(args.get("message") or {})
        message = tg_java.message_object(data, 0)
        chat = tgnet_bridge.ChatActivity(int(data.get("dialog_id") or 0))
        param, _ = _run_virtual("copy_text", chat, "ChatActivity.getMessageContent", [message, 0, True],
                                original=lambda p: text)
        result = param.getResult() if hasattr(param, "getResult") else None
        if result is None:
            return None
        result = str(result)
        return result if result != text else None
    return None


def _dialog_name(dialog_id, text):
    import tg_player
    import tgnet_bridge
    cell = tg_player.DialogCell(None)
    cell.currentDialogId = dialog_id
    cell.nameString = text
    pinned = {}
    if dialog_id > 0:
        user = tgnet_bridge.get_user(dialog_id)
        if user is None:
            return None
        cell.user = user
        pinned[("user", dialog_id)] = user
    elif dialog_id < 0:
        chat = tgnet_bridge.get_chat(-dialog_id)
        if chat is None:
            return None
        cell.chat = chat
        pinned[("chat", -dialog_id)] = chat

    def shown():
        if cell.nameString != text:
            return str(cell.nameString)
        if cell.user is not None:
            first = str(getattr(cell.user, "first_name", "") or "")
            last = str(getattr(cell.user, "last_name", "") or "")
            return (first + " " + last).strip() or text
        if cell.chat is not None:
            return str(getattr(cell.chat, "title", "") or text)
        return text

    with tgnet_bridge.pin_peers(pinned):
        _run_virtual("dialog_update", cell, "DialogCell.update", [0])
        result = {"value": text}

        def build(param):
            result["value"] = shown()
            return None
        _run_virtual("dialog_name", cell, "DialogCell.buildLayout", [], original=build)
    value = result["value"]
    return value if value and value != text else None


def _client_event(args):
    import tg_java
    import tgnet_bridge
    import _compat
    kind = str(args.get("kind") or "")
    data = args.get("message") or None
    message = tg_java.message_object(data, int(args.get("account") or 0)) if data else None
    dialog_id = int(args.get("dialog_id") or (data or {}).get("dialog_id") or 0)
    player = _media_controller(int(args.get("account") or 0))
    if kind == "play_message":
        _, cancelled = _run_virtual("player_playlist", player, "MediaController.setPlaylist",
                                    [tg_java.ArrayList([message] if message is not None else []), message, 0])
        if cancelled:
            return True
        _, cancelled = _run_virtual("play_message", player, "MediaController.playMessage", [message])
        if not cancelled:
            import tg_player
            _run_virtual("player_title", tg_player.current() or tg_player.AudioPlayerAlert(),
                         "AudioPlayerAlert.updateTitle",
                         [False])
        return cancelled
    if kind == "reply":
        enter = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
        _, cancelled = _run_virtual("reply", enter, "ChatActivityEnterView.setReplyingMessageObject",
                                    [message, None])
        return cancelled
    if kind == "start_call":
        user = int(args.get("user_id") or dialog_id or 0)
        _, cancelled = _run_virtual("start_call", _compat.Stub("VoIPHelper"), "VoIPHelper.startCall",
                                    [tgnet_bridge.get_user(user) if hasattr(tgnet_bridge, "get_user") else user,
                                     bool(args.get("video")), True, _compat._LaunchActivity.instance, None, None])
        return cancelled
    if kind == "player_next":
        return _run_virtual("player_next", player, "MediaController.playNextMessage", [])[1]
    if kind == "player_prev":
        return _run_virtual("player_prev", player, "MediaController.playPreviousMessage", [])[1]
    if kind == "player_stop":
        return _run_virtual("player_stop", player, "MediaController.cleanupPlayer", [True, True])[1]
    if kind == "transcribe":
        return _run_virtual("transcribe", __import__("tg_player").TranscribeButton(None, message), "TranscribeButton.onTap", [])[1]
    if kind == "message_menu":
        chat = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
        return _run_virtual("message_menu", chat, "ChatActivity.createMenu",
                            [_ChatMessageCell(message), True, False, 0.0, 0.0, False, False])[1]
    if kind == "send_reaction":
        reaction = _VisibleReaction(str(args.get("emoji") or ""), int(args.get("document_id") or 0))
        helper = _controller("SendMessagesHelper", int(args.get("account") or 0))
        return _run_virtual("send_reaction", helper, "SendMessagesHelper.sendReaction",
                            [message, tg_java.ArrayList([] if args.get("remove") else [reaction]), reaction,
                             False, True, tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None, None])[1]
    if kind == "notification":
        controller = _controller("NotificationsController", int(args.get("account") or 0))
        try:
            controller.pushMessages = tg_java.ArrayList([message] if message is not None else [])
        except Exception:
            pass
        return _run_virtual("notification", controller, "NotificationsController.showOrUpdateNotification",
                            [False])[1]
    if kind == "send_media":
        import tg_java_more2
        entries = []
        for index, path in enumerate(args.get("paths") or ()):
            entry = tg_java_more2.MediaController.PhotoEntry(0, index, 0, str(path), 0, False)
            entry.caption = str(args.get("caption") or "") or None
            entries.append(entry)
        chat = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
        return _run_virtual("send_media", chat, "ChatActivity.sendMedia",
                            [entries[0] if entries else None, None, True, 0, False, tg_java.ArrayList(entries)])[1]
    if kind == "select_message":
        chat = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
        return _run_virtual("select_message", chat, "ChatActivity.addToSelectedMessages",
                            [message, False, True])[1]
    if kind == "avatar_click":
        return _run_virtual("avatar_click", _ChatAvatarContainer(dialog_id, None),
                            "ChatAvatarContainer.onAvatarClick", [False])[1]
    if kind == "selection_start":
        chat = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
        _run_virtual("selection_start", chat, "ChatActivity.startMultiselect", [0])
        return False
    if kind == "selection_end":
        chat = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
        _run_virtual("selection_end", chat, "ChatActivity.hideActionMode", [])
        return False
    if kind == "compose_changed":
        chat = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
        _run_virtual("compose_changed", chat, "ChatActivityEnterView.checkSendButton", [True])
        return False
    if kind == "screen_open":
        import tg_java
        screen = str(args.get("screen") or "")
        target = {"plugins": ("screen_plugins", "com.exteragram.messenger.plugins.ui.PluginsActivity",
                              "PluginsActivity.createView"),
                  "sessions": ("screen_sessions", "org.telegram.ui.SessionsActivity", "SessionsActivity.createView"),
                  "proxies": ("screen_proxies", "org.telegram.ui.ProxyListActivity",
                              "ProxyListActivity.createView")}.get(screen)
        if target is not None:
            cls = tg_java.lookup(target[1])
            inner = cls._class if isinstance(cls, tg_java.JavaClassInfo) else cls
            try:
                this = inner() if isinstance(inner, type) else inner
            except Exception:
                this = inner
            _run_virtual(target[0], this, target[2], [])
        return False
    if kind == "forward":
        chat = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
        return _run_virtual("forward", chat, "ChatActivity.openForward",
                            [tg_java.ArrayList([message] if message is not None else [])])[1]
    if kind == "pinned_update":
        chat = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
        _run_virtual("pinned_update", chat, "ChatActivity.updatePinnedMessageView", [True])
        return False
    if kind == "theme_changed":
        theme = tg_java.lookup("org.telegram.ui.ActionBar.Theme")
        _run_virtual("theme_changed", theme, "Theme.applyTheme", [None])
        return False
    if kind == "attach_menu":
        chat = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
        return _run_virtual("attach_menu", chat, "ChatActivity.openAttachMenu", [])[1]
    if kind == "mention_search":
        import tg_java_more5
        adapter = tg_java_more5._MentionsAdapter(dialog_id)
        query = str(args.get("query") or "")
        _run_virtual("mention_search", adapter, "MentionsAdapter.searchUsernameOrHashtag",
                     [query, len(query), tg_java.ArrayList([]), False, False])
        return False
    if kind == "media_view_open":
        import tg_java_more2
        viewer = tg_java_more2.PhotoViewer.getInstance()
        return _run_virtual("media_view_open", viewer, "PhotoViewer.openPhoto",
                            [message, None, 0, 0, None])[1]
    if kind == "dialogs_search":
        _run_virtual("dialogs_search", tgnet_bridge.DialogsActivity(0), "DialogsActivity.showSearch",
                     [bool(args.get("show")), True, True])
        return False
    return False


_send_menu_actions = {}


def _send_menu(args):
    import tg_java_more2
    import tgnet_bridge
    options = tg_java_more2.ItemOptions()
    try:
        dialog_id = int(_extera.current_peer() or 0)
    except Exception:
        dialog_id = 0
    preview = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
    _run_virtual("send_menu", preview, "MessageSendPreview.setItemOptions", [options])
    _send_menu_actions.clear()
    result = []
    for index, (text, action) in enumerate(options._items):
        if not text:
            continue
        _send_menu_actions[index + 1] = action
        result.append({"id": index + 1, "text": str(text)})
    return result


def _send_menu_click(args):
    import tg_java_more2
    action = _send_menu_actions.get(int(args.get("id") or 0))
    if action is None:
        return False
    try:
        tg_java_more2._run_action(action)
    except Exception:
        log(f"send menu action failed:\n{traceback.format_exc(limit=4)}")
    return True


def _profile_rows(args):
    import tg_profile
    try:
        return tg_profile.rows(int(args.get("dialog_id") or 0), args)
    except Exception:
        log(f"profile rows failed:\n{traceback.format_exc(limit=4)}")
    return []


def _player_menu(args):
    import tg_player
    action = str(args.get("action") or "")
    try:
        if action == "open":
            alert = tg_player.opened()
            _run_virtual("player_title", alert, "AudioPlayerAlert.updateTitle", [False])
            return True
        if action == "close":
            tg_player.closed()
            return True
        if action == "items":
            return tg_player.menu_items()
        if action == "click":
            return tg_player.menu_click(int(args.get("id") or 0))
    except Exception:
        log(f"player menu failed:\n{traceback.format_exc(limit=4)}")
    return [] if action == "items" else False


_CONTROLLER_GETTERS = {
    "MediaController": "get_media_controller",
    "SendMessagesHelper": "get_send_messages_helper",
    "NotificationsController": "get_notifications_controller",
}


def _controller(name, account=0):
    import client_utils
    import _compat
    getter = getattr(client_utils, _CONTROLLER_GETTERS.get(name, ""), None)
    return getter(account) if callable(getter) else _compat.Stub(name)


def _media_controller(account=0):
    return _controller("MediaController", account)


class _VisibleReaction:
    _java_name = "org.telegram.ui.Components.Reactions.ReactionsLayoutInBubble$VisibleReaction"

    def __init__(self, emoji, document_id):
        self.emojicon = emoji or None
        self.documentId = int(document_id or 0)
        self.isStar = False
        self.isEffect = False

    def equals(self, other):
        return isinstance(other, _VisibleReaction) and other.emojicon == self.emojicon             and other.documentId == self.documentId

    def __eq__(self, other):
        return self.equals(other)

    def __hash__(self):
        return hash((self.emojicon, self.documentId))

    def __repr__(self):
        return "VisibleReaction(%s)" % (self.emojicon or self.documentId)


def _file_open_hook(args):
    import file_utils
    import tgnet_bridge
    import _compat
    import tg_java
    data = args.get("message") or None
    message = tg_java.message_object(data, 0) if data else None
    dialog_id = int((data or {}).get("dialog_id") or 0)
    fragment = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
    _, cancelled = _run_virtual("file_open", __import__("tg_java").lookup("org.telegram.messenger.AndroidUtilities"),
                                "AndroidUtilities.openForView",
                                [message, _compat._LaunchActivity.instance, None, False])
    if cancelled:
        return True
    try:
        return bool(file_utils.FilesController.dispatch(
            str(args.get("path") or ""), str(args.get("place") or "ChatActivity"),
            message, fragment, _compat._LaunchActivity.instance))
    except Exception:
        log(f"file handler failed:\n{traceback.format_exc(limit=4)}")
        return False


def _open_url_hook(args):
    import _compat
    import tg_java
    url = str(args.get("url") or "")
    if any(r.instance and r.instance.__dict__.get("_tg_plg_virtual_link_click") for r in _records.values()):
        import tg_java_more
        import tgnet_bridge
        try:
            dialog_id = int(_extera.current_peer() or 0)
        except Exception:
            dialog_id = 0
        span = tg_java_more.URLSpan(url)
        chat = tgnet_bridge.ChatActivity(dialog_id) if dialog_id else None
        _, cancelled = _run_virtual("link_click", chat, "ChatActivity.didPressMessageUrl", [span, False, None, None])
        if cancelled:
            return True
    cls = _compat._Browser
    if not tg_java.has_shim_hooks(cls, "openUrl"):
        return False
    _compat._BROWSER_EXTERNAL[0] = False
    try:
        cls.openUrl(_compat._LaunchActivity.instance, url)
    finally:
        handled = not _compat._BROWSER_EXTERNAL[0]
        _compat._BROWSER_EXTERNAL[0] = True
    return handled


def _screen_event(args):
    import tgnet_bridge
    screen = str(args.get("screen") or "")
    dialog_id = int(args.get("dialog_id") or 0)
    if screen == "chat":
        previous = _screen_state.get("chat", 0)
        if previous and previous != dialog_id:
            _virtual_screen("chat_close", tgnet_bridge.ChatActivity(previous), "ChatActivity.onPause")
        _screen_state["chat"] = dialog_id
        if dialog_id and dialog_id != previous:
            _virtual_screen("chat_open", tgnet_bridge.ChatActivity(dialog_id), "ChatActivity.onResume")
        elif not dialog_id:
            _virtual_screen("dialogs_open", tgnet_bridge.DialogsActivity(0), "DialogsActivity.onResume")
    elif screen == "profile" and dialog_id:
        _screen_state["profile"] = dialog_id
        _virtual_screen("profile_open", __import__("tg_profile").activity(dialog_id), "ProfileActivity.onResume")
        return True
    if screen == "chat":
        profile = _screen_state.pop("profile", 0)
        if profile:
            _virtual_screen("profile_close", tgnet_bridge.ProfileActivity(profile), "ProfileActivity.onPause")
        if dialog_id and not previous:
            _virtual_screen("dialogs_close", tgnet_bridge.DialogsActivity(0), "DialogsActivity.onPause")
    return True


def _virtual_incoming(account, update):
    import tg_java
    import _compat
    if not any(r.instance and r.instance.__dict__.get("_tg_plg_virtual_incoming") for r in _records.values()):
        return
    message = tg_java.message_object(update, account)
    values = tg_java.ArrayList([message])
    import tgnet_bridge
    _run_virtual("incoming", tgnet_bridge.MessagesController.getInstance(account),
                 "MessagesController.processNewMessages",
                 [values, int(update.get("dialog_id") or 0), False, False], account=account)


def _event(args):
    import client_utils
    kind = args.get("type")
    account = args.get("account", 0)
    base = _base()
    if kind == "update":
        name = args.get("name", "")
        update = args.get("update") or {}
        if name == "updateDeleteMessages" and isinstance(update, dict):
            import tgnet_bridge
            import tg_java
            _run_virtual("messages_deleted", tgnet_bridge.MessagesController.getInstance(account),
                         "MessagesController.deleteMessages",
                         [tg_java.ArrayList([int(update.get("id") or 0)]), int(update.get("dialog_id") or 0)],
                         account=account)
            return True
        if name == "updateNewMessage" and isinstance(update, dict):
            _virtual_incoming(account, update)
            try:
                import tg_android
                import tg_java
                if _observers.get(tg_android.NotificationCenter.didReceiveNewMessages):
                    tg_android.post_new_message(account, update, tg_java.message_object(update, account))
            except Exception:
                log(f"didReceiveNewMessages failed: {traceback.format_exc(limit=3)}")
        for record in _records.values():
            if not record.instance:
                continue
            method = type(record.instance).on_update_hook
            if method is base.BasePlugin.on_update_hook:
                continue
            try:
                with client_utils.hook_scope(account):
                    with _plugin_context(record.id):
                        record.instance.on_update_hook(name, account, update)
            except Exception:
                log(f"[{record.id}] update hook failed:\n{traceback.format_exc(limit=4)}")
        return True
    if kind == "updates":
        name = args.get("name", "")
        updates = args.get("updates") or {}
        for record in _records.values():
            if not record.instance:
                continue
            method = type(record.instance).on_updates_hook
            if method is base.BasePlugin.on_updates_hook:
                continue
            try:
                with client_utils.hook_scope(account):
                    with _plugin_context(record.id):
                        record.instance.on_updates_hook(name, account, updates)
            except Exception:
                log(f"[{record.id}] updates hook failed:\n{traceback.format_exc(limit=4)}")
        return True
    if kind == "screen":
        return _screen_event(args)
    if kind == "app":
        name = str(args.get("name", ""))
        if name in ("app_resume", "app_pause"):
            import _compat
            _virtual_screen(name, _compat._LaunchActivity.instance,
                            "LaunchActivity.onResume" if name == "app_resume" else "LaunchActivity.onPause")
        event = base.AppEvent.from_java(name)
        if event is None:
            return False
        for record in _records.values():
            if not record.instance:
                continue
            try:
                with _plugin_context(record.id):
                    record.instance.on_app_event(event)
            except Exception:
                log(f"[{record.id}] app event failed:\n{traceback.format_exc(limit=4)}")
        return True
    if kind == "notification":
        notification_id = int(args.get("id", 0))
        payload = args.get("args") or {}
        for delegate in list(_observers.get(notification_id, [])):
            try:
                with owner_scope(_delegate_owner(delegate)):
                    delegate.didReceivedNotification(notification_id, account, payload)
            except Exception:
                log(f"notification delegate failed:\n{traceback.format_exc(limit=4)}")
        return True
    if kind == "intent":
        from intents import IntentsManager
        context = dict(args.get("context") or {})
        if args.get("before"):
            import _compat
            intent = _compat._Intent(_compat._Intent.ACTION_VIEW, _compat._Uri.parse(context.get("url") or ""))
            _, cancelled = _run_virtual("intent", _compat._LaunchActivity.instance, "LaunchActivity.handleIntent",
                                        [intent, False, False, False])
            if cancelled:
                return True
        return IntentsManager.dispatch(bool(args.get("before")), context)
    if kind == "webview":
        import tg_webview
        return tg_webview.dispatch(args)
    if kind == "peers_picked":
        import tg_pickers
        return tg_pickers.dispatch(args)
    if kind == "webview_nav":
        import tg_webview
        return tg_webview.navigate(args)
    if kind == "sheet_closed":
        import android_views
        return android_views.handle_sheet_closed(args.get("id"))
    return False


def _request_hook_dispatch(args):
    import client_utils
    base = _base()
    stage = args.get("stage")
    name = args.get("name", "")
    account = args.get("account", 0)
    payload = args.get("payload") or {}
    ordered = _matching_request_plugins(name)
    if stage == "pre":
        for plugin_id in ordered:
            record = _records.get(plugin_id)
            if not record or not record.instance:
                continue
            method = type(record.instance).pre_request_hook
            if method is base.BasePlugin.pre_request_hook:
                continue
            try:
                with client_utils.hook_scope(account):
                    with _plugin_context(plugin_id):
                        result = record.instance.pre_request_hook(name, account, payload)
            except Exception:
                log(f"[{plugin_id}] pre_request_hook failed:\n{traceback.format_exc(limit=4)}")
                continue
            if result is None:
                continue
            strategy = getattr(result, "strategy", base.HookStrategy.DEFAULT)
            if strategy == base.HookStrategy.CANCEL:
                return {"strategy": "cancel"}
            if strategy in (base.HookStrategy.MODIFY, base.HookStrategy.MODIFY_FINAL) \
                    and getattr(result, "request", None) is not None:
                return {"strategy": "modify", "request": result.request}
        return {"strategy": "continue"}
    if stage == "post":
        for plugin_id in ordered:
            record = _records.get(plugin_id)
            if not record or not record.instance:
                continue
            method = type(record.instance).post_request_hook
            if method is base.BasePlugin.post_request_hook:
                continue
            try:
                with client_utils.hook_scope(account):
                    with _plugin_context(plugin_id):
                        record.instance.post_request_hook(
                            name, account, args.get("response"), args.get("error"))
            except Exception:
                log(f"[{plugin_id}] post_request_hook failed:\n{traceback.format_exc(limit=4)}")
        return {"strategy": "continue"}
    return {"strategy": "continue"}


def _request_callback(args):
    import client_utils
    return client_utils.extera_host_dispatch_callback(
        args.get("id"), args.get("response"), args.get("error"),
        raw=args.get("raw"), code=args.get("code", 0))


def _view_click(args):
    import android_views
    return android_views.dispatch_click(args.get("id"))


def _text_changed(args):
    import android_views
    return android_views.dispatch_text_changed(args.get("id"), args.get("text"))


def _view_checked(args):
    import android_views
    return android_views.dispatch_checked(args.get("id"), bool(args.get("checked")))


def _view_progress(args):
    import android_views
    return android_views.dispatch_progress(args.get("id"), int(args.get("progress") or 0),
                                           str(args.get("phase") or "change"))


def _install(args):
    import shutil
    import capability_scan
    path = args["path"]
    meta = read_metadata(path)
    os.makedirs(PLUGINS_DIR, exist_ok=True)
    import tg_elyx
    extension = tg_elyx.canonical_extension(path) if tg_elyx.is_elyx(path) else ".plugin"
    target = os.path.join(PLUGINS_DIR, meta["id"] + extension)
    for other in (".plugin", ".elyx", ".eaf"):
        stale = os.path.join(PLUGINS_DIR, meta["id"] + other)
        if other != extension and os.path.exists(stale):
            try:
                os.remove(stale)
            except OSError:
                pass
    old = _records.get(meta["id"])
    if old:
        _deactivate(old)
    if os.path.abspath(path) != os.path.abspath(target):
        shutil.copyfile(path, target)
    record = Record(target, meta)
    try:
        record.capabilities = capability_scan.scan(target)
    except Exception:
        record.capabilities = {}
    _records[record.id] = record
    if isinstance(args.get("shown"), list):
        consent(record.id, [str(k) for k in args.get("granted") or []], [str(k) for k in args["shown"]])
    _set_enabled_state(record.id, True)
    if not _safe_mode:
        _activate(record)
    return record.info()


def _delete(args):
    record = _records.pop(args["id"], None)
    if not record:
        return False
    _deactivate(record)
    query = globals().get("_tg_plg_query")
    if query is not None:
        try:
            query("forget", record.id, None, None, None)
        except Exception:
            pass
    try:
        os.remove(record.path)
    except Exception:
        pass
    return True


def _set_enabled(args):
    record = _records.get(args["id"])
    if record is not None:
        try:
            import tg_android
            import tg_java
            controller = tg_android.PluginsController
            if tg_java.has_shim_hooks(controller, "setPluginEnabled"):
                _HOST_CALL["setPluginEnabled"] = True
                try:
                    controller.getInstance().setPluginEnabled(record.id, bool(args["enabled"]))
                finally:
                    _HOST_CALL.pop("setPluginEnabled", None)
                return record.info()
        except Exception:
            log(f"setPluginEnabled hook failed:\n{traceback.format_exc(limit=4)}")
    return _set_enabled_core(args)


def _set_enabled_core(args):
    record = _records.get(args["id"])
    if not record:
        return None
    if _safe_mode and args["enabled"]:
        info = record.info()
        info["blocked"] = True
        return info
    _set_enabled_state(record.id, args["enabled"])
    if args["enabled"] and not _safe_mode:
        _activate(record)
    else:
        _deactivate(record)
    return record.info()


def _setting_changed(args):
    import ui.settings as settings
    plugin_id = args["id"]
    item = settings.find_item(plugin_id, args["index"])
    if item is None:
        return False
    key = getattr(item, "key", None)
    value = args.get("value")
    if key:
        set_setting(plugin_id, key, value)
    if type(item).__name__ == "Custom":
        uitem = getattr(item, "item", None)
        if uitem is not None:
            uitem.checked = bool(value)
        return _setting_click({"id": plugin_id, "index": args["index"]})
    callback = getattr(item, "on_change", None)
    if callback:
        try:
            with _plugin_context(plugin_id):
                callback(value)
        except Exception:
            log(f"[{plugin_id}] on_change failed:\n{traceback.format_exc(limit=4)}")
    kick_overlay_draw()
    sync_emulated_hooks()
    return True


def _setting_click(args):
    import ui.settings as settings
    plugin_id = args["id"]
    item = settings.find_item(plugin_id, args["index"])
    if item is None:
        return False
    if args.get("long"):
        callback = getattr(item, "on_long_click", None)
    else:
        callback = getattr(item, "on_click", None) or getattr(item, "on_long_click", None)
    if not callback:
        return False
    try:
        with _plugin_context(plugin_id):
            try:
                callback(_setting_view(item))
            except TypeError:
                callback()
    except Exception:
        log(f"[{plugin_id}] on_click failed:\n{traceback.format_exc(limit=4)}")
    return True


def _alert_click(args):
    import ui.alert as alert
    alert.dispatch(args["id"], args["which"])
    return True


def _trust(args):
    path = args.get("path")
    digest = args.get("hash") or (file_sha256(path) if path else None)
    if digest:
        _add_trusted(digest)
    return True


def _untrust(args):
    path = args.get("path")
    digest = args.get("hash") or (file_sha256(path) if path else None)
    hashes = _trusted_hashes()
    if not digest or digest not in hashes:
        return False
    hashes.discard(digest)
    try:
        with open(_trusted_path(), "w", encoding="utf-8") as f:
            json.dump(sorted(hashes), f)
    except Exception as e:
        log(f"trusted save failed: {e}")
    return True


def _is_trusted(args):
    return is_trusted_file(args["path"])


def _set_unknown_sources(args):
    global _unknown_allowed
    _unknown_allowed = bool(args.get("enabled"))
    for record in list(_records.values()):
        if not is_enabled(record.id) or _safe_mode:
            continue
        if record.instance is None and not record.library:
            _activate(record)
        elif _blocked_reason(record):
            _deactivate(record)
            record.error = _blocked_reason(record)
    return [r.info() for r in _records.values()]


def _capability_lines(args):
    import capability_scan
    return capability_scan.locations(args["path"])


def _source(args):
    path = args.get("path")
    if not path and args.get("id") in _records:
        path = _records[args["id"]].path
    try:
        import tg_dex
        return tg_dex.code_text(path)
    except Exception:
        with open(path, "rb") as f:
            data = f.read(4 * 1024 * 1024)
        return data.decode("utf-8", "replace")


def _guard_preview(args):
    import plugin_guard
    path = args.get("path")
    if not path and args.get("id") in _records:
        path = _records[args["id"]].path
    try:
        return plugin_guard.preview(path)
    except Exception:
        return _source({"path": path})


def _guard_scan(args):
    import plugin_guard
    path = args.get("path")
    if not path and args.get("id") in _records:
        path = _records[args["id"]].path
    return plugin_guard.scan(path)


_JAVA_ROOTS = ("java", "javax", "android", "androidx", "org", "com", "kotlin", "dalvik", "de", "me")


def api_gaps(path):
    import ast
    import tg_java
    import metadata_parser
    try:
        tree = ast.parse(metadata_parser.read_source(path))
    except Exception:
        return []
    names = set()
    for node in ast.walk(tree):
        if isinstance(node, ast.ImportFrom) and node.module and node.module.split(".")[0] in _JAVA_ROOTS:
            for alias in node.names:
                names.add(node.module + "." + alias.name)
        elif isinstance(node, ast.Call) and getattr(node.func, "id", getattr(node.func, "attr", "")) in (
                "find_class", "jclass", "autoclass"):
            if node.args and isinstance(node.args[0], ast.Constant) and isinstance(node.args[0].value, str):
                names.add(node.args[0].value)
    gaps = []
    for name in sorted(names):
        try:
            found = tg_java.lookup(name)
        except Exception:
            found = None
        cls = found._class if isinstance(found, tg_java.JavaClassInfo) else found
        if found is None or (isinstance(cls, type) and cls.__dict__.get("_tg_plg_stub") is True):
            gaps.append(name.rsplit(".", 1)[-1].replace("$", "."))
    return gaps


def _metadata(args):
    meta = read_metadata(args["path"])
    result = dict(meta)
    try:
        import capability_scan
        result["capabilities"] = capability_scan.scan(args["path"])
    except Exception:
        result["capabilities"] = {}
    try:
        gaps = api_gaps(args["path"])
        if gaps:
            result["capabilities"]["unsupported"] = gaps
    except Exception:
        pass
    return result


def _init(args):
    global PLUGINS_DIR, SETTINGS_DIR, _safe_mode
    PLUGINS_DIR = args["plugins"]
    SETTINGS_DIR = args["settings"]
    _safe_mode = bool(args.get("safe_mode"))
    global _unknown_allowed
    _unknown_allowed = bool(args.get("unknown_sources"))
    _compat.install()
    import plugin_settings
    plugin_settings.configure(SETTINGS_DIR)
    plugin_settings.set_notifier(lambda plugin_id: _extera.settings_changed(plugin_id))
    os.makedirs(PLUGINS_DIR, exist_ok=True)
    os.makedirs(SETTINGS_DIR, exist_ok=True)
    import requirements_installer
    requirements_installer.configure(
        os.path.join(os.path.dirname(PLUGINS_DIR), "plugin_deps"))
    import tg_java
    tg_java.set_language(args.get("lang"))
    import tg_runtime
    tg_runtime.install_os_mapping()
    import tg_elyx
    tg_elyx.install_api(sys.modules[__name__])
    if not args.get("sandbox_off"):
        import tg_sandbox
        tg_sandbox.install(
            sys.modules[__name__],
            PLUGINS_DIR,
            SETTINGS_DIR,
            os.path.dirname(PLUGINS_DIR),
            os.path.join(os.path.dirname(PLUGINS_DIR), "plugin_deps"),
            interactive=bool(args.get("sandbox_prompts", True)),
            level=int(args.get("sandbox_level", 0) or 0))
        sys.modules.pop("tg_sandbox", None)
    load_all()
    if not args.get("include_list", True):
        return []
    return [r.info() for r in _records.values()]


def _set_safe_mode(args):
    global _safe_mode
    enabled = bool(args.get("enabled"))
    if enabled == _safe_mode:
        return [r.info() for r in _records.values()]
    if enabled:
        _safe_mode = True
        for record in list(_records.values()):
            _deactivate(record)
    else:
        state = _load_state()
        state.update(dict.fromkeys(_records, False))
        _save_state(state)
        _safe_mode = False
    return [r.info() for r in _records.values()]


def _reload(args):
    record = _records.get(args["id"])
    if not record:
        return False
    _deactivate(record)
    if is_enabled(record.id) and not _safe_mode:
        _activate(record)
    return record.info()


def _shutdown(args):
    global _overlay_gen, _overlay_pending
    _overlay_gen += 1
    _overlay_pending = False
    try:
        clear_fn = getattr(_extera, "views_overlay_clear", None)
        if clear_fn is not None:
            clear_fn()
    except Exception:
        pass
    for record in list(_records.values()):
        _deactivate(record)
    return True


_METHODS = {
    "init": _init,
    "shutdown": _shutdown,
    "reload": _reload,
    "safe_mode": _set_safe_mode,
    "trust": _trust,
    "is_trusted": _is_trusted,
    "untrust": _untrust,
    "unknown_sources": _set_unknown_sources,
    "source": _source,
    "guard_preview": _guard_preview,
    "capability_lines": _capability_lines,
    "list": lambda args: [r.info() for r in _records.values()],
    "send_hook": _send_hook,
    "settings": lambda args: _settings_items(args["id"]),
    "setting_changed": _setting_changed,
    "setting_click": _setting_click,
    "alert_click": _alert_click,
    "open_url_hook": _open_url_hook,
    "send_menu": _send_menu,
    "send_menu_click": _send_menu_click,
    "file_open_hook": _file_open_hook,
    "client_event": _client_event,
    "player_menu": _player_menu,
    "profile_rows": _profile_rows,
    "ui_hook": _ui_hook,
    "menu_list": _menu_list,
    "menu_click": _menu_click,
    "install": _install,
    "delete": _delete,
    "set_enabled": _set_enabled,
    "metadata": _metadata,
    "guard_scan": _guard_scan,
    "event": _event,
    "request_hook": _request_hook_dispatch,
    "request_callback": _request_callback,
    "view_click": _view_click,
    "text_changed": _text_changed,
    "view_checked": _view_checked,
    "view_progress": _view_progress,
    "scale_select_scroll": _scale_select_scroll,
    "reset_select_scroll": _reset_select_scroll,
    "media_viewer_image": _media_viewer_image,
    "media_viewer_close": _media_viewer_close,
    "ui_action": _ui_action,
}


def _file_picked(args):
    import tg_picker
    return tg_picker.picked(args.get("token"), args.get("paths") or [])


def _port_prepare(args):
    import tg_porter
    path = str(args.get("path") or "")
    if not path and args.get("id") in _records:
        path = _records[args["id"]].path
    meta = read_metadata(path)
    try:
        import capability_scan
        capabilities = capability_scan.scan(path)
    except Exception:
        capabilities = {}
    result = tg_porter.prepare(path, meta, capabilities)
    result["name"] = str(meta.get("name") or meta.get("id") or "")
    return result


def _port_check(args):
    import tg_porter
    prepared = args.get("prepared") or {}
    need = tg_porter.needed(args.get("answer"), prepared)
    if need:
        return {
            "code": "",
            "report": "",
            "need": need,
            "errors": ["NEED: " + ", ".join(need)],
            "fix": tg_porter.need_prompt(need),
        }
    code, report = tg_porter.extract(args.get("answer"))
    code = tg_porter.autofix(code)
    errors = tg_porter.check(code, args.get("prepared") or {})
    if not errors and not tg_porter.has_function(code):
        return {"code": "", "report": report, "parsed": tg_porter.parse_report(report), "nothing": True,
                "errors": [], "fix": ""}
    return {
        "code": code,
        "report": report,
        "parsed": tg_porter.parse_report(report),
        "errors": errors,
        "fix": tg_porter.fix_prompt(errors) if errors else "",
    }


def _port_save(args):
    import tg_porter
    out_dir = os.path.join(os.path.dirname(PLUGINS_DIR), "ai_ports")
    return tg_porter.save(str(args.get("code") or ""), args.get("prepared") or {}, out_dir)


_METHODS.update({
    "file_picked": _file_picked,
    "port_prepare": _port_prepare,
    "port_check": _port_check,
    "port_save": _port_save,
})


def dispatch(method, payload):
    try:
        args = json.loads(payload) if payload else {}
        with _lock:
            result = _METHODS[method](args)
        return json.dumps({"ok": True, "result": result}, ensure_ascii=False)
    except Exception:
        error = traceback.format_exc(limit=6)
        log(f"dispatch {method} failed:\n{error}")
        return json.dumps({"ok": False, "error": error}, ensure_ascii=False)

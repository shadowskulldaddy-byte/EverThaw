#!/usr/bin/env python3
"""
Everthaw free Fab content installer (Unreal Engine 5.9).

Talks ONLY to Epic's official Unreal MCP server running in the local editor
(default http://127.0.0.1:8000/mcp) and ONLY calls Epic's official FabToolset
tools discovered live from that server.  It does not contact fab.com, does not
scrape anything, does not handle credentials, never buys/claims/checks out,
and never accepts a licence for you.  Standard library only.

Safety model
------------
* Tool and argument names are discovered from the live MCP schemas and mapped
  by normalised name.  If the mapping is missing or ambiguous the program
  writes FabMcpDiagnostic.json next to the project and stops (fail closed).
* Inventory pages free, unreal-engine listings and your Fab library.
* Only asset_pack Unreal content whose offered engine version is <= 5.9 is
  eligible.  Code plugins, complete projects, other formats, incompatible,
  mature (by default) and ambiguous items are listed, never installed.
* Immediately before each install the listing details are re-checked: at
  least one licence must be genuinely free (limited-time-free unowned items
  are skipped).  Details are fetched per item at install time, not for the
  whole inventory, because the inventory may contain thousands of listings.
* One download at a time.  InstallFabListing is fire-and-forget, so the next
  item starts only after the editor log shows the Fab workflow completed for
  that listing id.  On timeout the item is marked "unknown" and the run stops.
* Nothing is deleted or moved.  State is resumable.
"""
import argparse
import csv
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

TARGET_ENGINE = (5, 9)
DEFAULT_URL = "http://127.0.0.1:8000/mcp"
PROTOCOL_VERSION = "2025-06-18"
CONFIRM_PHRASE = "INSTALL FREE FAB"
EULA_PHRASE = "I HAVE READ THE FAB EULA"


class InstallerError(Exception):
    pass


class ToolError(InstallerError):
    pass


class FatalStop(InstallerError):
    """Login / EULA / payment / rate-limit / corruption style stop."""


def now_iso():
    return datetime.now(timezone.utc).isoformat(timespec="seconds")


def log(msg=""):
    print(msg, flush=True)


# ---------------------------------------------------------------- name mapping
def norm(name):
    """Normalise a tool/parameter name: last dotted segment, alphanumerics, lower."""
    name = str(name).strip().split(".")[-1].split("/")[-1]
    return re.sub(r"[^a-z0-9]", "", name.lower())


# canonical logical tool -> accepted normalised names
TOOL_ALIASES = {
    "search_listings": {"searchfablistings"},
    "search_library": {"searchfabmylibrary"},
    "listing_details": {"getfablistingdetails"},
    "install_listing": {"installfablisting"},
    "sign_in": {"fabsignin"},
}
REQUIRED_TOOLS = ["search_listings", "search_library", "listing_details", "install_listing"]

PARAM_ALIASES = {
    "keywords": {"keywords", "keyword", "query"},
    "sort_by": {"sortby", "sort"},
    "free_only": {"bfreeonly", "freeonly", "free"},
    "asset_formats": {"assetformats", "assetformatlist", "formats"},
    "count": {"count", "limit", "pagesize"},
    "cursor": {"cursor", "nextcursor"},
    "listing_id": {"listingid", "id"},
    "asset_format": {"assetformat"},
    "engine_version": {"engineversion"},
    "distribution_method": {"distributionmethod"},
    "title": {"title"},
    "file_id": {"fileid"},
}
# logical params that MUST be present in the live schema before we call a tool
REQUIRED_PARAMS = {
    "search_listings": ["sort_by", "free_only", "asset_formats", "count", "cursor"],
    "search_library": ["sort_by", "count", "cursor"],
    "listing_details": ["listing_id"],
    "install_listing": ["listing_id", "asset_format", "engine_version",
                        "distribution_method", "title"],
    "sign_in": [],
}


def map_params(tool_key, schema):
    """Map logical params to live schema property names. Fail closed."""
    props = {}
    if isinstance(schema, dict):
        props = schema.get("properties") or {}
    if not isinstance(props, dict) or not props:
        if REQUIRED_PARAMS.get(tool_key):
            raise InstallerError(
                "Tool %s exposed no input schema properties; refusing to guess." % tool_key)
        return {}
    by_norm = {}
    for prop in props:
        by_norm.setdefault(norm(prop), []).append(prop)
    mapped = {}
    for logical, aliases in PARAM_ALIASES.items():
        hits = []
        for alias in aliases:
            hits.extend(by_norm.get(alias, []))
        hits = sorted(set(hits))
        if len(hits) > 1:
            raise InstallerError(
                "Ambiguous parameter mapping for %s.%s: %s" % (tool_key, logical, hits))
        if hits:
            mapped[logical] = hits[0]
    missing = [p for p in REQUIRED_PARAMS.get(tool_key, []) if p not in mapped]
    if missing:
        raise InstallerError(
            "Tool %s schema is missing required parameter(s) %s (live properties: %s); "
            "refusing to guess." % (tool_key, missing, sorted(props)))
    return mapped


def map_tools(candidates):
    """
    candidates: list of dicts {name, toolset (or None), schema}
    Returns {logical: candidate-with-'params'}. Fail closed on ambiguity/missing.
    """
    found = {}
    for logical, aliases in TOOL_ALIASES.items():
        hits = [c for c in candidates if norm(c.get("name", "")) in aliases]
        # de-duplicate identical name+toolset
        seen, uniq = set(), []
        for h in hits:
            key = (h.get("toolset"), h.get("name"))
            if key not in seen:
                seen.add(key)
                uniq.append(h)
        if len(uniq) > 1:
            raise InstallerError(
                "Ambiguous tool mapping for %s: %s"
                % (logical, [(h.get("toolset"), h.get("name")) for h in uniq]))
        if uniq:
            tool = dict(uniq[0])
            tool["params"] = map_params(logical, tool.get("schema"))
            found[logical] = tool
    missing = [t for t in REQUIRED_TOOLS if t not in found]
    if missing:
        raise InstallerError(
            "Official FabToolset tool(s) not found via MCP: %s. Enable the Fab, "
            "Unreal MCP and toolsets plugins in the editor, restart it, and try again."
            % missing)
    return found


def build_args(tool, logical_values):
    """Only send parameters the live schema actually declares."""
    args = {}
    for logical, value in logical_values.items():
        if value is None:
            continue
        live = tool.get("params", {}).get(logical)
        if live:
            args[live] = value
    return args


# ------------------------------------------------------------------- MCP client
def parse_rpc_body(text):
    """Parse a JSON-RPC body, tolerating an SSE (text/event-stream) reply."""
    text = (text or "").strip()
    if not text:
        return None
    try:
        return json.loads(text)
    except ValueError:
        pass
    messages = []
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("data:"):
            payload = line[5:].strip()
            if payload and payload != "[DONE]":
                try:
                    messages.append(json.loads(payload))
                except ValueError:
                    continue
    if not messages:
        raise InstallerError("Unparseable MCP response: %r" % text[:400])
    # Prefer the message carrying a result/error (the actual reply).
    for msg in reversed(messages):
        if isinstance(msg, dict) and ("result" in msg or "error" in msg):
            return msg
    return messages[-1]


def extract_tool_payload(result):
    """Turn an MCP tools/call result into Python data (dict/list/str)."""
    if not isinstance(result, dict):
        return result
    texts = []
    for block in result.get("content") or []:
        if isinstance(block, dict) and block.get("type") == "text":
            texts.append(str(block.get("text", "")))
    if result.get("isError"):
        raise ToolError("\n".join(texts).strip() or "MCP tool returned an error")
    if isinstance(result.get("structuredContent"), (dict, list)):
        return unwrap_json(result["structuredContent"])
    if texts:
        joined = "\n".join(texts).strip()
        return unwrap_json(joined)
    return result


def unwrap_json(value):
    """Parse JSON strings, including a single-key wrapper around a JSON string."""
    for _ in range(4):
        if isinstance(value, str):
            stripped = value.strip()
            if stripped[:1] in "{[":
                try:
                    value = json.loads(stripped)
                    continue
                except ValueError:
                    return value
            return value
        if isinstance(value, dict) and len(value) == 1:
            key = next(iter(value))
            inner = value[key]
            if key.lower() in ("result", "value", "return", "output", "text", "data") \
                    and isinstance(inner, str) and inner.strip()[:1] in "{[":
                value = inner
                continue
        return value
    return value


class McpClient:
    def __init__(self, url=DEFAULT_URL, timeout=180, opener=None):
        parsed = urllib.parse.urlparse(url)
        if parsed.scheme != "http" or parsed.hostname not in ("127.0.0.1", "localhost", "::1"):
            raise InstallerError(
                "MCP URL must be plain http on localhost (got %r). This tool never "
                "talks to a remote server." % url)
        self.url = url
        self.timeout = timeout
        self.session_id = None
        self.protocol_version = PROTOCOL_VERSION
        self._id = 0
        self._opener = opener or urllib.request.urlopen

    def _post(self, payload):
        headers = {
            "Content-Type": "application/json",
            # No text/event-stream and no progress token => plain JSON reply.
            "Accept": "application/json",
        }
        if self.session_id:
            headers["Mcp-Session-Id"] = self.session_id
            headers["MCP-Protocol-Version"] = self.protocol_version
        request = urllib.request.Request(
            self.url, data=json.dumps(payload).encode("utf-8"),
            headers=headers, method="POST")
        try:
            with self._opener(request, timeout=self.timeout) as response:
                session = response.headers.get("Mcp-Session-Id")
                if session:
                    self.session_id = session
                return response.status, response.read().decode("utf-8", "replace")
        except urllib.error.HTTPError as exc:
            body = exc.read().decode("utf-8", "replace") if exc.fp else ""
            if exc.code == 429:
                raise FatalStop("MCP server returned HTTP 429 (rate limit). Stopping.")
            raise InstallerError("MCP HTTP %s: %s" % (exc.code, body[:500]))

    def call(self, method, params=None):
        self._id += 1
        payload = {"jsonrpc": "2.0", "id": self._id, "method": method}
        if params is not None:
            payload["params"] = params
        _status, body = self._post(payload)
        message = parse_rpc_body(body)
        if not isinstance(message, dict):
            raise InstallerError("Unexpected MCP reply to %s: %r" % (method, body[:400]))
        if message.get("error"):
            err = message["error"]
            raise ToolError("MCP %s error: %s" % (
                method, err.get("message") if isinstance(err, dict) else err))
        return message.get("result")

    def notify(self, method, params=None):
        payload = {"jsonrpc": "2.0", "method": method}
        if params is not None:
            payload["params"] = params
        self._post(payload)

    def initialize(self):
        result = self.call("initialize", {
            "protocolVersion": PROTOCOL_VERSION,
            "capabilities": {},
            "clientInfo": {"name": "everthaw-fab-free-installer", "version": "1.0"},
        }) or {}
        if isinstance(result, dict) and result.get("protocolVersion"):
            self.protocol_version = str(result["protocolVersion"])
        if not self.session_id:
            raise InstallerError(
                "MCP initialize returned no Mcp-Session-Id header; cannot continue safely.")
        self.notify("notifications/initialized")
        return result

    def list_tools(self):
        tools, cursor = [], None
        for _ in range(50):
            params = {"cursor": cursor} if cursor else {}
            result = self.call("tools/list", params) or {}
            tools.extend(result.get("tools") or [])
            cursor = result.get("nextCursor")
            if not cursor:
                break
        return tools

    def call_tool(self, name, arguments=None):
        result = self.call("tools/call", {"name": name, "arguments": arguments or {}})
        return extract_tool_payload(result)


# --------------------------------------------------------------- tool discovery
def parse_toolset_catalog(text):
    """list_toolsets returns lines like '- Name: description' (also tolerate JSON)."""
    if isinstance(text, dict):
        names = []
        for key in ("toolsets", "names", "results"):
            value = text.get(key)
            if isinstance(value, dict):
                names.extend(value.keys())
            elif isinstance(value, list):
                names.extend(v.get("name") if isinstance(v, dict) else v for v in value)
        return [str(n) for n in names if n]
    if isinstance(text, list):
        return [str(v.get("name") if isinstance(v, dict) else v) for v in text if v]
    names = []
    for line in str(text or "").splitlines():
        line = line.strip()
        if line.startswith("- "):
            line = line[2:].strip()
        elif not line:
            continue
        # Name is up to the first ': ' or whitespace; toolset names contain no spaces.
        match = re.match(r"^([A-Za-z0-9_.\-/]+)", line)
        if match:
            names.append(match.group(1))
    return names


class FabTools:
    """Discovered FabToolset tools plus how to dispatch them."""

    def __init__(self, client, tools, mode, diagnostic):
        self.client = client
        self.tools = tools
        self.mode = mode            # "tool_search" or "direct"
        self.diagnostic = diagnostic

    def call(self, logical, logical_values):
        tool = self.tools[logical]
        arguments = build_args(tool, logical_values)
        if self.mode == "tool_search":
            payload = {"tool_name": tool["name"], "arguments": arguments}
            if tool.get("toolset"):
                payload["toolset_name"] = tool["toolset"]
            return self.client.call_tool("call_tool", payload)
        return self.client.call_tool(tool["name"], arguments)


def discover_fab_tools(client):
    listed = client.list_tools()
    diagnostic = {"tools_list": listed}
    names = {str(t.get("name")) for t in listed if isinstance(t, dict)}
    try:
        if {"list_toolsets", "describe_toolsets", "call_tool"} <= names:
            catalog = client.call_tool("list_toolsets", {})
            diagnostic["list_toolsets"] = catalog
            toolset_names = parse_toolset_catalog(catalog)
            fab_names = [n for n in toolset_names if "fab" in norm(n)]
            if not fab_names:
                raise InstallerError(
                    "No Fab toolset in list_toolsets (%s). Enable Fab + the toolsets "
                    "plugins, restart the editor, and try again." % toolset_names)
            described = client.call_tool("describe_toolsets", {
                "toolset_names": fab_names, "include_schemas": True})
            diagnostic["describe_toolsets"] = described
            candidates = []
            toolsets = (described or {}).get("toolsets") if isinstance(described, dict) else None
            if not isinstance(toolsets, dict) or not toolsets:
                raise InstallerError("describe_toolsets returned no toolsets object.")
            for toolset_name, spec in toolsets.items():
                for tool in (spec or {}).get("tools") or []:
                    if isinstance(tool, dict) and tool.get("name"):
                        candidates.append({
                            "name": tool["name"], "toolset": toolset_name,
                            "schema": tool.get("inputSchema") or tool.get("input_schema")})
            # Schemas may be omitted by some builds; ask describe_tools before failing.
            required_names = {a for t in REQUIRED_TOOLS for a in TOOL_ALIASES[t]}
            if candidates and any(norm(c["name"]) in required_names
                                  and not (c["schema"] or {}).get("properties")
                                  for c in candidates) \
                    and "describe_tools" in names:
                wanted = []
                for c in candidates:
                    if norm(c["name"]) in {a for s in TOOL_ALIASES.values() for a in s}:
                        wanted.append(c["name"] if "." in c["name"]
                                      else "%s.%s" % (c["toolset"], c["name"]))
                if wanted:
                    extra = client.call_tool("describe_tools", {"tool_names": wanted})
                    diagnostic["describe_tools"] = extra
                    specs = (extra or {}).get("tools") if isinstance(extra, dict) else None
                    if isinstance(specs, dict):
                        for c in candidates:
                            for key, spec in specs.items():
                                if norm(key) == norm(c["name"]) and isinstance(spec, dict):
                                    schema = spec.get("inputSchema") or spec.get("input_schema")
                                    if schema:
                                        c["schema"] = schema
            return FabTools(client, map_tools(candidates), "tool_search", diagnostic)

        candidates = [{"name": t.get("name"), "toolset": None,
                       "schema": t.get("inputSchema") or t.get("input_schema")}
                      for t in listed if isinstance(t, dict) and t.get("name")]
        return FabTools(client, map_tools(candidates), "direct", diagnostic)
    except InstallerError as exc:
        exc.diagnostic = diagnostic
        raise


# ------------------------------------------------------------------ eligibility
def parse_engine_version(value):
    if value is None:
        return None
    match = re.search(r"(\d+)[._](\d+)", str(value))
    if not match:
        match = re.search(r"^(\d+)$", str(value).strip())
        return (int(match.group(1)), 0) if match else None
    return int(match.group(1)), int(match.group(2))


def classify(item, allow_mature=False):
    """Return (category, reason, chosen_install_option_or_None)."""
    if not isinstance(item, dict) or not item.get("listingId"):
        return "ambiguous", "missing listingId", None
    if item.get("free") is not True:
        return "not_free", "search did not report free=true", None
    if item.get("mature") is True and not allow_mature:
        return "mature", "18+ content, skipped by default", None
    options = item.get("installOptions")
    if not isinstance(options, list) or not options:
        return "non_ue", "no install options in this editor", None
    ue = [o for o in options if isinstance(o, dict)
          and str(o.get("assetFormat", "")).lower() == "unreal-engine"]
    if not ue:
        return "non_ue", "no unreal-engine install option", None
    packs = []
    others = []
    for option in ue:
        method = str(option.get("distributionMethod")
                     or item.get("distributionMethod") or "").lower()
        (packs if method == "asset_pack" else others).append((method, option))
    if not packs:
        method = others[0][0] if others else ""
        if method == "code_plugin":
            return "code_plugin", "editor code plugin (needs restart); not installed here", None
        if method == "complete_project":
            return "complete_project", "complete project; not project content", None
        return "other_distribution", "distributionMethod=%r" % (method or None), None
    if len(packs) > 1:
        return "ambiguous", "more than one unreal-engine asset_pack option", None
    option = dict(packs[0][1])
    option.setdefault("distributionMethod", "asset_pack")
    version = parse_engine_version(option.get("engineVersion"))
    if version is None:
        return "ambiguous", "install option has no readable engineVersion", None
    if version > TARGET_ENGINE:
        return "incompatible", "offered engine version %s is newer than 5.9" \
            % option.get("engineVersion"), None
    return "eligible", "free unreal-engine asset_pack, engine %s" \
        % option.get("engineVersion"), option


def check_details_free(details, owned=False):
    """Return (ok, reason, [free licence names]). Exact-free check before install."""
    if not isinstance(details, dict):
        return False, "listing details were not a JSON object", []
    licences = details.get("licenses")
    if not isinstance(licences, list) or not licences:
        return False, "listing details reported no licences", []
    if details.get("limitedTimeFree") is True and not owned:
        return False, ("limited-time free and not in your library; add it on Fab "
                       "yourself first if you want it"), []
    free_names = []
    for licence in licences:
        if not isinstance(licence, dict) or licence.get("free") is not True:
            continue
        price = licence.get("price")
        if price is not None:
            try:
                if float(price) != 0.0:
                    continue
            except (TypeError, ValueError):
                continue
        free_names.append(str(licence.get("name") or licence.get("licenseId") or "free licence"))
    if not free_names:
        return False, "no licence is exactly free in the listing details", []
    return True, "free licence(s): " + ", ".join(free_names), free_names


FATAL_PATTERNS = [
    (r"\beula\b|licen[cs]e agreement|content license", "licence/EULA refusal"),
    (r"not signed in|nobody is signed in|sign[ -]?in|log[ -]?in|unauthori[sz]ed|authentication",
     "Fab sign-in problem"),
    (r"payment|checkout|purchase|price changed|not free", "payment/price problem"),
    (r"rate[ -]?limit|too many requests|\b429\b", "rate limit"),
    (r"corrupt|missing plugin|failed to load.*plugin", "project/plugin problem"),
]


def fatal_reason(message):
    text = str(message or "").lower()
    for pattern, label in FATAL_PATTERNS:
        if re.search(pattern, text):
            return label
    return None


def is_signin_error(message):
    return bool(re.search(r"not signed in|nobody is signed in|sign[ -]?in|log[ -]?in",
                          str(message or "").lower()))


# --------------------------------------------------------------------- paging
def page_all(fetch, label, max_pages=2000, delay=0.5, sleep=time.sleep):
    """
    fetch(cursor) -> {'results': [...], 'nextCursor': ...}
    De-duplicates by listingId. Raises (never silently truncates) on the page cap.
    """
    items, seen, cursors, cursor = [], set(), set(), ""
    for page in range(1, max_pages + 1):
        data = fetch(cursor)
        if not isinstance(data, dict) or not isinstance(data.get("results"), list):
            raise InstallerError("%s page %d was not {results:[...]}: %r"
                                 % (label, page, str(data)[:400]))
        new = 0
        for item in data["results"]:
            listing_id = item.get("listingId") if isinstance(item, dict) else None
            key = listing_id or json.dumps(item, sort_keys=True, default=str)
            if key in seen:
                continue
            seen.add(key)
            items.append(item)
            new += 1
        log("  %s page %d: %d result(s), %d new, %d total"
            % (label, page, len(data["results"]), new, len(items)))
        cursor = data.get("nextCursor") or ""
        if not cursor:
            return items
        if cursor in cursors:
            raise InstallerError("%s returned a repeated cursor; stopping rather "
                                 "than looping forever." % label)
        cursors.add(cursor)
        if delay:
            sleep(delay)
    raise InstallerError(
        "%s hit the configured page cap (%d pages, %d items) and Fab says more "
        "exist. Nothing was silently truncated: re-run with a higher --max-pages."
        % (label, max_pages, len(items)))


# ------------------------------------------------------------------ editor log
class LogWatcher:
    """Reads only log content written after construction (per-file offsets)."""

    def __init__(self, log_dir):
        self.log_dir = Path(log_dir)
        self.offsets = {}
        for path in self._files():
            try:
                self.offsets[path] = path.stat().st_size
            except OSError:
                pass

    def _files(self):
        try:
            return sorted(self.log_dir.glob("*.log"))
        except OSError:
            return []

    def new_text(self):
        chunks = []
        for path in self._files():
            try:
                size = path.stat().st_size
                offset = self.offsets.get(path, 0)
                if size < offset:          # rotated / truncated
                    offset = 0
                if size > offset:
                    with open(path, "rb") as handle:
                        handle.seek(offset)
                        chunks.append(handle.read().decode("utf-8", "replace"))
                self.offsets[path] = size
            except OSError:
                continue
        return "\n".join(chunks)


def wait_for_workflow(watcher, listing_id, timeout=3600, poll=5,
                      sleep=time.sleep, clock=time.monotonic):
    """
    Wait for the editor's LogFab workflow line for this listing.
    Returns 'completed', 'cancelled' or 'timeout'.
    """
    done = re.compile(r"Fab workflow completed for asset\s+%s\b" % re.escape(str(listing_id)))
    cancelled = re.compile(r"Fab workflow cancelled for asset\s+%s\b" % re.escape(str(listing_id)))
    start = clock()
    buffer = ""
    last_report = 0
    while True:
        buffer += watcher.new_text()
        if done.search(buffer):
            return "completed"
        if cancelled.search(buffer):
            return "cancelled"
        buffer = buffer[-20000:]
        elapsed = clock() - start
        if elapsed >= timeout:
            return "timeout"
        if elapsed - last_report >= 60:
            last_report = elapsed
            log("    still waiting for the editor to finish (%d min elapsed, "
                "timeout %d min)..." % (elapsed // 60, timeout // 60))
        sleep(min(poll, max(0.01, timeout - elapsed)))


# ------------------------------------------------------------------------ state
class State:
    def __init__(self, path):
        self.path = Path(path)
        self.data = {"version": 1, "items": {}}
        if self.path.exists():
            try:
                loaded = json.loads(self.path.read_text(encoding="utf-8"))
                if isinstance(loaded, dict) and isinstance(loaded.get("items"), dict):
                    self.data = loaded
                else:
                    raise ValueError("unexpected shape")
            except (ValueError, OSError) as exc:
                raise InstallerError(
                    "Existing %s is unreadable (%s). Move it aside yourself if you "
                    "want to start over; this tool will not delete it." % (self.path, exc))

    def status(self, listing_id):
        return (self.data["items"].get(str(listing_id)) or {}).get("status")

    def record(self, listing_id, status, **fields):
        entry = dict(self.data["items"].get(str(listing_id)) or {})
        entry.update(fields)
        entry["status"] = status
        entry["updated"] = now_iso()
        self.data["items"][str(listing_id)] = entry
        self.save()

    def save(self):
        self.data["updated"] = now_iso()
        tmp = self.path.with_suffix(self.path.suffix + ".tmp")
        tmp.write_text(json.dumps(self.data, indent=2, ensure_ascii=False), encoding="utf-8")
        os.replace(tmp, self.path)


def free_gb(path):
    return shutil.disk_usage(str(path)).free / float(1024 ** 3)


def check_disk(path, min_free_gb):
    available = free_gb(path)
    if available < min_free_gb:
        raise FatalStop(
            "Only %.1f GB free on the project drive, below the %.1f GB safety "
            "floor. Stopping before downloading anything else." % (available, min_free_gb))
    return available


# ----------------------------------------------------------------------- editor
def tcp_open(url, timeout=2):
    parsed = urllib.parse.urlparse(url)
    try:
        with socket.create_connection((parsed.hostname, parsed.port or 80), timeout=timeout):
            return True
    except OSError:
        return False


def launch_editor(editor, project):
    """Start the editor minimised with just the project path (no unattended flags)."""
    log("Launching the editor minimised: %s" % editor)
    log("The editor must stay open for the whole run, and any prompt it shows "
        "(plugins, sign-in, restart) will block downloads until you answer it.")
    kwargs = {}
    if sys.platform.startswith("win"):
        startup = subprocess.STARTUPINFO()
        startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        startup.wShowWindow = 6          # SW_SHOWMINIMIZED
        kwargs["startupinfo"] = startup
    return subprocess.Popen([str(editor), str(project)], **kwargs)


SETUP_HELP = """\
Unreal MCP is not answering on {url}.

In Unreal Engine 5.9, with this project open:
  1. Edit > Plugins: enable Fab, Unreal MCP, and the toolsets (All Toolsets /
     Fab toolset). Restart the editor if it asks.
  2. Edit > Editor Preferences > Model Context Protocol (MCP Server):
     turn on Auto Start Server. Default port is 8000. Keep it on localhost.
  3. Open the Fab tab once and sign in to Fab yourself.
  4. Leave the editor open and run this again.
Nothing was downloaded."""


def connect(url, editor=None, project=None, wait_seconds=600, no_launch=False):
    if tcp_open(url):
        client = McpClient(url)
        client.initialize()
        return client
    if no_launch or not editor or not Path(editor).exists():
        raise InstallerError(SETUP_HELP.format(url=url))
    launch_editor(editor, project)
    log("Waiting up to %d minutes for Unreal MCP (first launch can be slow; "
        "answer any editor prompts)..." % (wait_seconds // 60))
    deadline = time.monotonic() + wait_seconds
    while time.monotonic() < deadline:
        if tcp_open(url):
            try:
                client = McpClient(url)
                client.initialize()
                return client
            except (InstallerError, OSError) as exc:
                log("  MCP port is up but not ready yet (%s); retrying..." % exc)
        time.sleep(10)
    raise InstallerError(SETUP_HELP.format(url=url))


# ---------------------------------------------------------------------- reports
CSV_FIELDS = ["listingId", "title", "seller", "category", "reason", "owned",
              "free", "mature", "listingType", "distributionMethod",
              "offeredEngineVersion", "engineVersions", "assetFormats",
              "licenses", "fabUrl", "downloadSize"]


def inventory_row(entry):
    item, option = entry["item"], entry.get("option") or {}
    licences = item.get("licenses") or []
    return {
        "listingId": item.get("listingId", ""),
        "title": item.get("title", ""),
        "seller": item.get("seller", ""),
        "category": entry["category"],
        "reason": entry["reason"],
        "owned": entry["owned"],
        "free": item.get("free", ""),
        "mature": item.get("mature", ""),
        "listingType": item.get("listingType", ""),
        "distributionMethod": option.get("distributionMethod")
        or item.get("distributionMethod", ""),
        "offeredEngineVersion": option.get("engineVersion", ""),
        "engineVersions": ";".join(str(v) for v in item.get("engineVersions") or []),
        "assetFormats": ";".join(str(v) for v in item.get("assetFormats") or []),
        "licenses": ";".join(str(l.get("name", "")) for l in licences if isinstance(l, dict)),
        "fabUrl": item.get("fabUrl", ""),
        "downloadSize": "UNKNOWN",   # FabToolset does not expose a size
    }


def write_inventory(root, entries, counts, disk_gb):
    (root / "FabFreeInventory.json").write_text(json.dumps({
        "generated": now_iso(), "targetEngine": "5.9", "counts": counts,
        "note": "Download sizes are UNKNOWN: Epic's FabToolset does not expose them. "
                "Exact free licence is re-checked per item immediately before install.",
        "entries": entries}, indent=2, ensure_ascii=False, default=str), encoding="utf-8")
    with open(root / "FabFreeInventory.csv", "w", newline="", encoding="utf-8-sig") as handle:
        writer = csv.DictWriter(handle, fieldnames=CSV_FIELDS)
        writer.writeheader()
        for entry in entries:
            writer.writerow(inventory_row(entry))
    eligible = [e for e in entries if e["category"] == "eligible"]
    lines = ["Fab free content inventory - %s" % now_iso(),
             "Target: Unreal Engine 5.9 project content (asset_pack only)",
             "Free disk on project drive: %.1f GB" % disk_gb,
             "Download sizes: UNKNOWN (FabToolset does not expose them)",
             "", "Counts:"]
    lines += ["  %-20s %d" % (k, counts[k]) for k in sorted(counts)]
    lines += ["", "First 25 eligible titles:"]
    lines += ["  - %s (%s) %s" % (e["item"].get("title", "?"),
                                   (e.get("option") or {}).get("engineVersion", "?"),
                                   e["item"].get("fabUrl", "")) for e in eligible[:25]]
    text = "\n".join(lines) + "\n"
    (root / "FabFreeSummary.txt").write_text(text, encoding="utf-8")
    return text


def write_report(root, state, note=""):
    counts = {}
    for entry in state.data["items"].values():
        counts[entry.get("status", "?")] = counts.get(entry.get("status", "?"), 0) + 1
    lines = ["Fab free install report - %s" % now_iso(),
             "Free disk on project drive: %.1f GB" % free_gb(root), ""]
    lines += ["  %-14s %d" % (k, counts[k]) for k in sorted(counts)] or ["  (nothing yet)"]
    if note:
        lines += ["", note]
    lines += ["", "Items:"]
    for listing_id, entry in sorted(state.data["items"].items(),
                                    key=lambda kv: str(kv[1].get("title", ""))):
        lines.append("  [%s] %s - %s %s" % (entry.get("status"), entry.get("title", "?"),
                                             listing_id, entry.get("reason", "")))
    lines.append("")
    lines.append("'completed' means the editor log showed the Fab workflow completed "
                 "for that listing; 'unknown' needs your manual check in the editor.")
    (root / "FabFreeInstallReport.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")


# ------------------------------------------------------------------------- main
def validate_project(project):
    project = Path(project).expanduser()
    if project.suffix.lower() != ".uproject" or not project.is_file():
        raise InstallerError("Not an existing .uproject file: %s" % project)
    try:
        data = json.loads(project.read_text(encoding="utf-8-sig"))
    except (ValueError, OSError) as exc:
        raise InstallerError("Could not read %s as JSON: %s" % (project, exc))
    association = str(data.get("EngineAssociation", "")).strip()
    if association != "5.9":
        raise InstallerError(
            "This project's EngineAssociation is %r, not '5.9'. Stopping: this "
            "package targets UE 5.9 only (do not point it at a 5.3 project). If it "
            "is a 5.9 source build with a GUID association, open it in 5.9 and "
            "save, or edit nothing and ask for help." % association)
    return project.resolve()


def run(args, client=None, ask=input):
    project = validate_project(args.project)
    root = project.parent
    log("Project : %s" % project)
    log("BACK UP THE PROJECT FIRST. This adds third-party content to it; it never "
        "deletes or moves existing content, but a backup is your undo button.")
    log("Free disk: %.1f GB (safety floor %.1f GB)" % (free_gb(root), args.min_free_gb))

    if client is None:
        client = connect(args.mcp_url, args.editor, project,
                         wait_seconds=args.editor_wait, no_launch=args.no_launch)
    try:
        fab = discover_fab_tools(client)
    except InstallerError as exc:
        diagnostic = getattr(exc, "diagnostic", None)
        if diagnostic is not None:
            path = root / "FabMcpDiagnostic.json"
            path.write_text(json.dumps(diagnostic, indent=2, default=str), encoding="utf-8")
            log("Wrote MCP diagnostic dump: %s" % path)
        raise
    log("MCP mode: %s; Fab tools: %s" % (fab.mode, {
        k: v["name"] for k, v in sorted(fab.tools.items())}))

    # Library first: details/install need a signed-in Fab session, so fail early.
    log("\nReading your Fab library (to mark what you already own)...")
    try:
        library = page_all(
            lambda cursor: fab.call("search_library", {
                "sort_by": "newest", "count": 24, "cursor": cursor or None}),
            "library", max_pages=args.max_pages, delay=args.delay)
    except ToolError as exc:
        if is_signin_error(exc):
            raise InstallerError(
                "Nobody is signed in to Fab in the editor (%s).\nOpen the Fab tab in "
                "the editor, sign in yourself, leave the editor open, and run this "
                "again. Nothing was downloaded; this tool never handles credentials."
                % exc)
        raise
    owned_ids = {str(i.get("listingId")) for i in library if isinstance(i, dict)}

    log("\nInventorying free unreal-engine Fab listings (this can take a while)...")
    listings = page_all(
        lambda cursor: fab.call("search_listings", {
            "sort_by": "title", "free_only": True, "asset_formats": "unreal-engine",
            "count": 24, "cursor": cursor or None}),
        "free listings", max_pages=args.max_pages, delay=args.delay)

    entries, counts = [], {}
    for item in listings:
        category, reason, option = classify(item, allow_mature=args.allow_mature)
        counts[category] = counts.get(category, 0) + 1
        entries.append({"item": item, "category": category, "reason": reason,
                        "option": option,
                        "owned": str(item.get("listingId")) in owned_ids})
    counts["total_listings"] = len(listings)
    counts["library_items"] = len(library)
    summary = write_inventory(root, entries, counts, free_gb(root))
    log("\n" + summary)
    log("Wrote FabFreeInventory.csv / .json and FabFreeSummary.txt in %s" % root)
    log("Code plugins, complete projects, non-UE, incompatible, mature and "
        "ambiguous items are listed there and are NEVER installed by this version.")

    state = State(root / "FabFreeInstallState.json")
    eligible = [e for e in entries if e["category"] == "eligible"]
    pending = []
    for entry in eligible:
        status = state.status(entry["item"]["listingId"])
        if status == "completed":
            continue
        if status in ("unknown", "in_progress") and not args.retry_unknown:
            continue   # may still be in flight / already imported: check manually
        if status == "failed" and not args.retry_failed:
            continue
        if status == "skipped" and not args.retry_skipped:
            continue
        pending.append(entry)
    log("\nEligible: %d   already done/held back: %d   pending this run: %d"
        % (len(eligible), len(eligible) - len(pending), len(pending)))
    if args.inventory_only:
        write_report(root, state, "Inventory-only run; nothing was downloaded.")
        log("Inventory-only run finished. Nothing was downloaded.")
        return 0
    if not pending:
        write_report(root, state, "Nothing pending.")
        log("Nothing pending to install.")
        return 0

    batch = pending[:args.max_items] if args.max_items else pending
    log("""
About to install %d free asset pack(s), one at a time, into:
  %s
Sizes are unknown, so this may be many gigabytes and many hours. It stops if
free disk drops below %.1f GB, on any login/EULA/payment/rate-limit problem,
after %d consecutive failures, or if a download does not report completion.
It is resumable: run it again to continue. The editor must stay open and the
laptop awake. 'Background' here means a minimised editor plus this console -
editor prompts can still block it.

Licences: you must have read the Fab EULA (https://www.fab.com/eula) and, where
it applies, the Epic Content License Agreement yourself. This script never
accepts a licence for you, and stops if Fab says one is unaccepted.
""" % (len(batch), project, args.min_free_gb, args.max_consecutive_failures))
    if ask("Type %s to continue: " % EULA_PHRASE).strip() != EULA_PHRASE:
        log("Licence acknowledgment not given. Nothing was downloaded.")
        return 2
    if ask("Type %s to start installing %d item(s): "
           % (CONFIRM_PHRASE, len(batch))).strip() != CONFIRM_PHRASE:
        log("Not confirmed. Nothing was downloaded.")
        return 2

    consecutive = 0
    done = 0
    for index, entry in enumerate(batch, 1):
        item, option = entry["item"], entry["option"]
        listing_id, title = item["listingId"], item.get("title", "")
        log("\n[%d/%d] %s" % (index, len(batch), title))
        if item.get("fabUrl"):
            log("    %s" % item["fabUrl"])
        try:
            check_disk(root, args.min_free_gb)
            details = fab.call("listing_details", {"listing_id": listing_id})
        except FatalStop as exc:
            write_report(root, state, "Stopped: %s" % exc)
            raise
        except ToolError as exc:
            if fatal_reason(exc):
                write_report(root, state, "Stopped (%s): %s" % (fatal_reason(exc), exc))
                raise FatalStop("%s: %s" % (fatal_reason(exc), exc))
            state.record(listing_id, "skipped", title=title,
                         reason="details unavailable: %s" % exc)
            log("    skipped - details unavailable: %s" % exc)
            continue
        ok, reason, free_licences = check_details_free(details, owned=entry["owned"])
        if not ok:
            state.record(listing_id, "skipped", title=title, reason=reason,
                         fabUrl=item.get("fabUrl", ""))
            log("    skipped - %s" % reason)
            continue
        log("    %s; engine %s; %.1f GB free"
            % (reason, option.get("engineVersion"), free_gb(root)))

        watcher = LogWatcher(root / "Saved" / "Logs")
        try:
            result = fab.call("install_listing", {
                "listing_id": listing_id,
                "asset_format": option.get("assetFormat"),
                "engine_version": option.get("engineVersion"),
                "distribution_method": option.get("distributionMethod"),
                "title": title,
            })
        except ToolError as exc:
            if fatal_reason(exc):
                state.record(listing_id, "failed", title=title, reason=str(exc))
                write_report(root, state, "Stopped (%s): %s" % (fatal_reason(exc), exc))
                raise FatalStop(
                    "%s: %s\nFix that in the editor/Fab yourself (for an EULA: open "
                    "the Fab plugin and choose Add to library or Download on an item), "
                    "then re-run to resume." % (fatal_reason(exc), exc))
            consecutive += 1
            state.record(listing_id, "failed", title=title, reason=str(exc))
            log("    failed: %s" % exc)
            if consecutive >= args.max_consecutive_failures:
                write_report(root, state, "Stopped after %d consecutive failures." % consecutive)
                raise FatalStop("Stopped after %d consecutive failures." % consecutive)
            continue

        status = str((result or {}).get("status", "")) if isinstance(result, dict) else ""
        message = str((result or {}).get("message", "")) if isinstance(result, dict) else str(result)
        if status == "choose-file":
            state.record(listing_id, "skipped", title=title,
                         reason="editor asked to choose a file (unexpected for unreal-engine)")
            log("    skipped - editor asked to choose a file; not guessing.")
            continue
        if status not in ("handed-to-editor", "already-in-progress"):
            if fatal_reason(message):
                state.record(listing_id, "failed", title=title, reason=message)
                write_report(root, state, "Stopped: %s" % message)
                raise FatalStop("%s: %s" % (fatal_reason(message), message))
            consecutive += 1
            state.record(listing_id, "failed", title=title,
                         reason="unexpected install status %r: %s" % (status, message))
            log("    failed - unexpected status %r: %s" % (status, message))
            if consecutive >= args.max_consecutive_failures:
                write_report(root, state, "Stopped after %d consecutive failures." % consecutive)
                raise FatalStop("Stopped after %d consecutive failures." % consecutive)
            continue

        state.record(listing_id, "in_progress", title=title, reason=status,
                     freeLicenses=free_licences, engineVersion=option.get("engineVersion"),
                     fabUrl=item.get("fabUrl", ""))
        log("    %s - waiting for the editor log to confirm completion..." % status)
        outcome = wait_for_workflow(watcher, listing_id, timeout=args.item_timeout)
        if outcome == "completed":
            consecutive = 0
            done += 1
            state.record(listing_id, "completed", title=title,
                         reason="editor log: Fab workflow completed")
            log("    completed. %.1f GB free." % free_gb(root))
        elif outcome == "cancelled":
            consecutive += 1
            state.record(listing_id, "failed", title=title,
                         reason="editor log: Fab workflow cancelled")
            log("    cancelled/failed in the editor.")
            if consecutive >= args.max_consecutive_failures:
                write_report(root, state, "Stopped after %d consecutive failures." % consecutive)
                raise FatalStop("Stopped after %d consecutive failures." % consecutive)
        else:
            state.record(listing_id, "unknown", title=title,
                         reason="no completion line in Saved/Logs within %d s"
                         % args.item_timeout)
            write_report(root, state, "Stopped: %s timed out and is 'unknown'." % title)
            raise FatalStop(
                "No completion line for %r within %d minutes. Marked 'unknown' and "
                "STOPPED so downloads do not stack up. Check the editor (it may be "
                "waiting on a prompt, or still downloading), then re-run; use "
                "--retry-unknown only once you know it is not installed/in flight."
                % (title, args.item_timeout // 60))
        if done and done % 10 == 0:
            log("  -- %d completed this run; %.1f GB free --" % (done, free_gb(root)))
            write_report(root, state)
        if args.delay:
            time.sleep(args.delay)

    write_report(root, state, "Run finished: %d completed this run." % done)
    log("\nFinished. %d completed this run. See FabFreeInstallReport.txt" % done)
    return 0


def build_parser():
    p = argparse.ArgumentParser(description="Install free Fab asset packs into a UE 5.9 "
                                            "project via Epic's official Unreal MCP/FabToolset.")
    p.add_argument("--project", required=True, help="path to the .uproject")
    p.add_argument("--editor", default="", help="path to UnrealEditor.exe (to launch if MCP is down)")
    p.add_argument("--mcp-url", default=DEFAULT_URL, help="localhost MCP URL")
    p.add_argument("--inventory-only", action="store_true", help="inventory and report; download nothing")
    p.add_argument("--max-items", type=int, default=0, help="max installs this run (0 = all pending)")
    p.add_argument("--min-free-gb", type=float, default=100.0, help="stop below this free disk (default 100)")
    p.add_argument("--max-pages", type=int, default=2000, help="page cap per search (24/page); hitting it is an error, never silent")
    p.add_argument("--delay", type=float, default=0.5, help="polite delay between pages/items, seconds")
    p.add_argument("--item-timeout", type=int, default=3600, help="seconds to wait for one download (default 3600)")
    p.add_argument("--editor-wait", type=int, default=600, help="seconds to wait for MCP after launching the editor")
    p.add_argument("--max-consecutive-failures", type=int, default=3)
    p.add_argument("--allow-mature", action="store_true", help="include 18+ listings (default: skip and list them)")
    p.add_argument("--retry-unknown", action="store_true")
    p.add_argument("--retry-failed", action="store_true")
    p.add_argument("--retry-skipped", action="store_true")
    p.add_argument("--no-launch", action="store_true", help="never launch the editor; MCP must already be up")
    return p


def main(argv=None):
    args = build_parser().parse_args(argv)
    try:
        return run(args)
    except KeyboardInterrupt:
        log("\nInterrupted. State is saved; an in-flight download may still be "
            "running in the editor - check it before re-running.")
        return 130
    except (InstallerError, OSError) as exc:
        log("\nSTOPPED: %s" % exc)
        return 1


if __name__ == "__main__":
    sys.exit(main())

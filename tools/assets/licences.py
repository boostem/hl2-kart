"""The asset licence rule, shared by fetch.py and tools/release/credits_audit.py (docs/asset-pipeline.md).

Any licence that lets the free, non-commercial mod ship the asset is fine, so this is a denylist: only a missing or
unknown licence and the names in DENIED are refused.
"""
import re

MISSING = {"", "-", "?", "none", "n/a"}
DENIED = {"unknown", "proprietary", "personal-use-only"}
# Licences (by their first word) that ask for nothing.
NO_CONDITIONS = ("cc0", "public-domain", "unlicense", "0bsd", "mit-0", "kenney")
# Royalty-free "use in your game" licences that don't let the files be passed on by themselves.
NO_STANDALONE = ("sonniss", "pixabay", "mixkit")
NEEDS_CREDIT = ("cc-by", "oga-by", "mit", "bsd", "apache", "isc", "gpl", "lgpl")


def normalise(licence):
    """'CC BY-SA 4.0' and 'CC-BY-SA-4.0' both become 'cc-by-sa-4.0'."""
    text = licence.strip().lower() if isinstance(licence, str) else ""
    return re.sub(r"[\s_]+", "-", text).removeprefix("licenseref-")


def refusal(licence):
    """Why this licence can't be used, or None if it can."""
    name = normalise(licence)
    if name in MISSING:
        return "no licence stated"
    if name in DENIED:
        return f"licence '{licence}' is not allowed"
    return None


def notes(licence, licence_url=None):
    """What whoever uses an allowed licence has to keep in mind."""
    name = normalise(licence)
    words = name.split("-")
    out = []
    if name.startswith(NO_CONDITIONS):
        return out
    if name.startswith(NEEDS_CREDIT):
        out.append("needs a credit: name the author and licence in CREDITS.md")
    if "sa" in words or words[0] in ("gpl", "lgpl"):
        out.append("share-alike: converted files stay under this licence")
    if "nc" in words:
        out.append("non-commercial: the mod has to stay free")
    if "nd" in words:
        out.append("no derivatives: a converted or edited file may not be shared")
    if name.startswith(NO_STANDALONE):
        out.append("royalty-free for use in a game: the files may not be passed on by themselves")
    if not out and not licence_url:
        out.append("not a licence this tool knows: give its text in licence_url")
    return out

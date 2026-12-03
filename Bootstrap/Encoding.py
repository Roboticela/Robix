"""Edition 1 decoding for configuration and source readers in the build driver."""
import codecs
import re


FORBIDDEN = re.compile(
    r"[\x00-\x08\x0b\x0c\x0e-\x1f\x7f-\x9f\u00ad\u034f\u061c\u115f-\u1160\u17b4-\u17b5"
    r"\u180b-\u180f\u200b-\u200f\u2028-\u202e\u2060-\u206f\u3164\ufdd0-\ufdef"
    r"\ufe00-\ufe0f\ufeff\uffa0\ufff9-\ufffb\U0001bca0-\U0001bca3\U0001d173-\U0001d17a\U000e0000-\U000e0fff]"
    r"|\r(?!\n)"
)
NONCHARACTER = re.compile("[" + "".join(chr((plane << 16) + end) for plane in range(17) for end in (0xfffe, 0xffff)) + "]")


def decode(data, path):
    from Formats import FormatError

    bom = len(codecs.BOM_UTF8) if data.startswith(codecs.BOM_UTF8) else 0
    payload = data[bom:]

    def fail(prefix, offset, reason):
        line = prefix.count("\n") + 1
        column = len(prefix.rsplit("\n", 1)[-1].replace("\r", "")) + 1
        raise FormatError(f"{path}:{line}:{column}: error [Encoding001] {reason} (byte {bom + offset})") from None

    try:
        source = payload.decode("utf-8")
    except UnicodeDecodeError as error:
        fail(payload[:error.start].decode("utf-8"), error.start, "invalid UTF-8 sequence")
    forbidden = min((match for rule in (FORBIDDEN, NONCHARACTER) if (match := rule.search(source))),
                    key=lambda match: match.start(), default=None)
    if forbidden:
        prefix = source[:forbidden.start()]
        reason = "isolated carriage return; use LF or CRLF" if forbidden[0] == "\r" else (
            "disallowed control, invisible character, or noncharacter")
        fail(prefix, len(prefix.encode("utf-8")), reason)
    return source

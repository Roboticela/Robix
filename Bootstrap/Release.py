"""Read the authoritative toolchain compatibility descriptor."""
from pathlib import Path
import re

from Formats import FormatError, Parser


DESCRIPTOR = Path(__file__).with_name("Release.rxp")
CHANNELS = ("Development", "Prerelease", "Production")
FIELDS = {
    "Version": "ToolchainRelease", "ReleaseChannel": "ReleaseChannel", "LanguageEdition": "LanguageEdition",
    "ManifestSchema": "ManifestSchema", "RuntimeAbi": "RuntimeAbi", "BootstrapAbi": "BootstrapAbi",
    "DistributionLayout": "LayoutVersion", "PackageVersionScheme": "PackageVersionScheme",
}


def read(path=DESCRIPTOR):
    values = Parser(path).manifest()
    if values.pop("Kind") != "Toolchain" or values.pop("Name") != "Robix" or values.keys() != FIELDS.keys():
        raise FormatError("Release.rxp must declare the Robix toolchain compatibility fields")
    if (not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", values["Version"]) or
            values["ReleaseChannel"] not in CHANNELS or values["PackageVersionScheme"] != "SemVerRelease" or
            any(not re.fullmatch(r"[1-9][0-9]*", values[field]) for field in
                ("LanguageEdition", "ManifestSchema", "RuntimeAbi", "BootstrapAbi", "DistributionLayout"))):
        raise FormatError("invalid Robix release metadata")
    return {key: int(values[field]) if key == "LayoutVersion" else values[field] for field, key in FIELDS.items()}


METADATA = read()


def metadata(channel=None):
    if channel and channel not in CHANNELS:
        raise FormatError("unknown Robix release channel")
    return {**METADATA, "ReleaseChannel": channel or METADATA["ReleaseChannel"]}


def descriptor(values):
    from json import dumps

    return "Toolchain Robix {\n" + "".join(f"    {field} = {dumps(str(values[name]))};\n"
                                          for field, name in FIELDS.items()) + "}\n"

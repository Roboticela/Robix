"""Build authorization, redaction, and package signature support."""
import base64
import os
from pathlib import Path
import re
import subprocess
import tempfile


SECRET_NAME = re.compile(r"(?:^|_)(?:TOKEN|PASSWORD|PASSPHRASE|SECRET|API_?KEY|ACCESS_?KEY|CREDENTIALS?)(?:_|$)", re.I)
SIGNATURE_NAMESPACE = "robix-package-v1"


def protected_environment(config=None):
    declared = {repo.get("CredentialEnvironment") for repo in (config or {}).get("Repository", {}).values()}
    explicit = os.environ.get("ROBIX_REDACT", "").split(",")
    names = {name.upper() for name in (*declared, *explicit) if name}
    return {name for name in os.environ if name.upper() in names or SECRET_NAME.search(name)}


def redact(text, config=None):
    values = {os.environ[name] for name in protected_environment(config) if os.environ.get(name)}
    if values:
        pattern = "|".join(re.escape(value) for value in sorted(values, key=lambda value: (-len(value), value)))
        text = re.sub(pattern, "[redacted]", text)
    return re.sub(r"(?i)(authorization:\s*(?:bearer|basic)\s+)[^\s,;]+", r"\1[redacted]", text)


def redact_data(data, config):
    if isinstance(data, dict):
        return {redact(key, config): redact_data(value, config) for key, value in data.items()}
    if isinstance(data, list):
        return [redact_data(value, config) for value in data]
    return redact(data, config) if isinstance(data, str) else data


def public_key(value):
    if not re.fullmatch(r"ssh-ed25519 [A-Za-z0-9+/]+={0,2}", value):
        return False
    try:
        raw = base64.b64decode(value.split()[1], validate=True)
    except ValueError:
        return False
    return raw.startswith(b"\0\0\0\x0bssh-ed25519\0\0\0\x20") and len(raw) == 51


def signature_message(candidate):
    return f"{SIGNATURE_NAMESPACE}\n{candidate.name}\n{candidate.version}\n{candidate.integrity}\n".encode("ascii")


def ssh(arguments, payload=None):
    from Formats import FormatError

    try:
        return subprocess.run(["ssh-keygen", *arguments], input=payload,
                              stdin=subprocess.DEVNULL if payload is None else None,
                              capture_output=True, timeout=15)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise FormatError("package signatures require OpenSSH ssh-keygen with sshsig support") from error


def sign(candidate, key):
    from Formats import FormatError

    identity = ssh(["-y", "-f", key.resolve()])
    if identity.returncode or not public_key(" ".join(identity.stdout.decode("ascii", errors="replace").split()[:2])):
        raise FormatError("package signing requires an Ed25519 key accessible to ssh-keygen")
    result = ssh(["-Y", "sign", "-f", key.resolve(), "-n", SIGNATURE_NAMESPACE], signature_message(candidate))
    if result.returncode or not result.stdout.startswith(b"-----BEGIN SSH SIGNATURE-----"):
        raise FormatError("package signing failed; supply an Ed25519 key accessible to ssh-keygen")
    return result.stdout


def verify_signature(candidate, key):
    from Formats import FormatError

    if not candidate.signature:
        raise FormatError(f"missing package signature for {candidate.name} {candidate.version}")
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        signature = work / "Package.sig"
        signers = work / "Signers"
        signature.write_bytes(candidate.signature)
        signers.write_text(f"robix-repository {key}\n", encoding="ascii")
        result = ssh(["-Y", "verify", "-f", signers, "-I", "robix-repository", "-n", SIGNATURE_NAMESPACE,
                      "-s", signature], signature_message(candidate))
    if result.returncode:
        raise FormatError(f"invalid package signature for {candidate.name} {candidate.version}")

"""Create an exclusively owned project scaffold."""
from pathlib import Path
import re
import sys

from Formats import FormatError, PROJECT_KINDS, load
import Layout


CONSOLE = "Import Robix.Core;\n\nFunction Main(): ExitCode { Return ExitCode.Success; }\n"
CONSOLE_TEST = ('// TestFor "../Source/Main.rx" Function Main\n'
                'Import Robix.Core;\n\nFunction Main(): ExitCode { Return SubjectMain(); }\n')
PROJECT_NAME = re.compile(r"[A-Z][A-Za-z0-9]*\Z")
RESERVED_NAMES = re.compile(r"(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])\Z", re.IGNORECASE)
APPLICATION_TEMPLATES = {
    "Console": {"Status": "Available", "Entry": "Source/Main.rx", "Folders": ["Source", "Tests"]},
    "Network": {"Status": "Reserved", "Entry": "Source/Main.rx", "Folders": ["Source", "Tests", "Assets"]},
    "Window": {"Status": "Reserved", "Entry": "Source/Main.rx", "Folders": ["Source", "Tests", "Assets"],
               "DeferredFrontend": ".rxu"},
}
BEDROCK_FOLDERS = ("Source", "Source/Hardware", "Native", "Native/Startup", "Native/Assembly",
                   "Native/Linker", "Native/Runtime")
BEDROCK_FOUNDATION = {"Runtime": "Freestanding", "Allocator": "None",
                      "Packages": ["Robix.Core", "Robix.Language", "Robix.Memory", "Robix.Interop"],
                      "Startup": "ProjectDefined", "PlatformLibraries": []}
BEDROCK_TEMPLATES = {
    "Kernel": {"Status": "Available", "Folders": ["Source/Kernel"], "Outputs": ["Executable", "Raw"]},
    "OS": {"Status": "Reserved", "Folders": ["Source/Kernel", "Source/Services"]},
    "BIOS": {"Status": "Reserved", "Folders": ["Source/Platform"]},
    "Driver": {"Status": "Reserved", "Folders": ["Source/Devices"]},
    "Bootloader": {"Status": "Reserved", "Folders": ["Source/Loader"]},
    "Firmware": {"Status": "Available", "Folders": ["Source/Board"], "Outputs": ["Executable", "Raw"]},
}


def templates():
    return {"Application": APPLICATION_TEMPLATES,
            "Canvas": {"Status": "Available", "Entry": "Main.rx", "Folders": []},
            "Bedrock": {kind: {**item, "Entry": "Source/Main.rx", "Foundation": BEDROCK_FOUNDATION,
                               "Folders": [*BEDROCK_FOLDERS, *item["Folders"]]}
                        for kind, item in BEDROCK_TEMPLATES.items()}}


def optional_folders(fields, folders, assets, tools):
    for enabled, name, field in ((assets, "Assets", "AssetsDirectory"), (tools, "Tools", "ToolsDirectory")):
        if enabled:
            folders.add(name)
            fields.append(f'{field} = "{name}";')


def canvas_files(assets, tools):
    fields = ['Category = "Canvas";', 'Entry = "Main.rx";', 'SourceDirectory = ".";', 'Allocator = "None";']
    folders = set()
    optional_folders(fields, folders, assets, tools)
    return fields, folders, {"Main.rx": "Function Main(): Int32 { Return 0; }\n"}


def application_files(kind, tests, assets, tools):
    fields = ['Category = "Application";', f'Kind = "{kind}";', 'Entry = "Source/Main.rx";',
              'SourceDirectory = "Source";', 'Runtime = "Hosted";']
    folders = {"Source"}
    files = {"Source/Main.rx": CONSOLE}
    if tests:
        folders.add("Tests")
        fields.append('TestDirectory = "Tests";')
        files["Tests/Main.test.rx"] = CONSOLE_TEST
    optional_folders(fields, folders, assets, tools)
    return fields, folders, files


def bedrock_files(name, kind, assets, tools):
    layout = BEDROCK_TEMPLATES[kind]
    fields = ['Category = "Bedrock";', f'Kind = "{kind}";', f'Runtime = "{BEDROCK_FOUNDATION["Runtime"]}";',
              f'Allocator = "{BEDROCK_FOUNDATION["Allocator"]}";', 'Entry = "Source/Main.rx";', 'SourceDirectory = "Source";',
              'EntryPoint = "Robix.Start";']
    folders = {*BEDROCK_FOLDERS, *layout["Folders"]}
    optional_folders(fields, folders, assets, tools)
    if layout["Status"] == "Available":
        fields += [f'Artifact {name} {{ Entry = "Source/Main.rx"; Emit = "Executable"; }}',
                   f'Artifact {name}Image {{ Entry = "Source/Main.rx"; Emit = "Raw"; }}']
    else:
        fields.append('TemplateStatus = "Reserved";')
    return fields, folders, {"Source/Main.rx": "Function Start(): Int32 { Return 0; }\n"}


def write_project(root, name, fields, folders, files):
    manifest = root / f"{name}.rxp"
    files = {**files, manifest.name: f'Project {name} {{\n    Layout = "Standard";\n' +
             "".join(f"    {field}\n" for field in fields) + "}\n"}
    added_root = False
    try:
        try:
            root.mkdir()
            added_root = True
        except FileExistsError:
            if root.is_symlink() or not root.is_dir() or root.resolve() != root:
                raise FormatError(f"{root}: project destination must be an unlinked directory")
        marker = root / ".RobixNew"
        try:
            marker.mkdir()
        except FileExistsError as error:
            raise FormatError(f"{root}: project destination is already in use") from error

        created_directories = []
        created_files = []
        try:
            if any(path != marker for path in root.iterdir()):
                raise FormatError(f"{root}: project destination must be empty")
            for folder in sorted(folders, key=lambda item: (item.count("/"), item)):
                path = root / folder
                path.mkdir()
                created_directories.append(path)
            for filename, content in files.items():
                path = root / filename
                with path.open("x", encoding="utf-8", newline="\n") as stream:
                    created_files.append(path)
                    stream.write(content)
            load(manifest)
        except BaseException:
            for path in reversed(created_files):
                path.unlink(missing_ok=True)
            for path in reversed(created_directories):
                if path.is_dir() and not any(path.iterdir()):
                    path.rmdir()
            raise
        finally:
            marker.rmdir()
    except BaseException:
        if added_root and root.is_dir() and not any(root.iterdir()):
            root.rmdir()
        raise
    return manifest


def prompt(label, default=None):
    try:
        answer = input(label).strip()
    except (EOFError, KeyboardInterrupt) as error:
        raise FormatError("project creation cancelled") from error
    return answer or default


def create_project(destination, build, *, name=None, category=None, kind=None, tests=True, assets=False, tools=False):
    current = Path.cwd().resolve()
    if destination is None:
        destination = prompt("Project name or . for the current directory: ")
        if not destination:
            raise FormatError("project creation requires a name")
        if category is None and sys.stdin.isatty():
            category = prompt("Category [Application]: ", "Application")
        if destination == "." and name is None and not PROJECT_NAME.fullmatch(current.name) and sys.stdin.isatty():
            name = prompt("Project name: ")
    project = name if name is not None else current.name if destination == "." else destination
    if (not PROJECT_NAME.fullmatch(project) or RESERVED_NAMES.fullmatch(project) or
            destination != "." and (name is not None or not PROJECT_NAME.fullmatch(destination))):
        raise FormatError("project name must use PascalCase")
    category = category or "Application"
    if category not in PROJECT_KINDS or (kind and kind not in PROJECT_KINDS[category]):
        raise FormatError("invalid project template category or kind")
    directory = current if destination == "." else current / destination
    Layout.allow_output(build, directory)
    if category == "Canvas":
        files = canvas_files(assets, tools)
    elif category == "Application":
        kind = kind or "Console"
        if APPLICATION_TEMPLATES[kind]["Status"] == "Reserved":
            raise FormatError(f"Application {kind} template is reserved")
        files = application_files(kind, tests, assets, tools)
    else:
        files = bedrock_files(project, kind or "Kernel", assets, tools)
    return write_project(directory, project, *files)

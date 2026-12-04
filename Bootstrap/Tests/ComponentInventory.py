"""Exercise supported bootstrap component layouts and reject placeholders."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from Components import check, check_shared_dependencies
from Formats import FormatError


def verify():
    root = Path(__file__).resolve().parents[2]
    check_shared_dependencies(root)
    rows = {row["Component"]: row for row in check(root)}
    assert len(rows) >= 20 and rows["SyntaxTree"]["State"] == "Reserved"
    assert "TypeSystem" in rows["Parsing"]["SharesDirectoryWith"]
    assert rows["LLVMLowering"]["Directory"] == "Bootstrap/Source/Lowering"

    with TemporaryDirectory() as temporary:
        fixture = Path(temporary)
        source = fixture / "Bootstrap/Source"
        source.mkdir(parents=True)
        registry = source.parent / "Components.json"
        registry.write_text('{"Sample":{"Source":"Bootstrap/Source/Sample.cpp","Anchor":"sample"}}', encoding="utf-8")
        implementation = source / "Sample.cpp"
        implementation.write_text("int sample() { return 42; }\n", encoding="utf-8")
        assert check(fixture)[0]["State"] == "Mapped"

        def rejects(message):
            try:
                check(fixture)
            except FormatError as error:
                assert message in str(error), error
            else:
                raise AssertionError(f"expected {message}")

        implementation.write_text("// int sample() { return 42; }\n", encoding="utf-8")
        rejects("empty implementation")
        implementation.write_text("int other() { return 42; }\n", encoding="utf-8")
        rejects("missing definition sample")
        implementation.write_text("int sample() { return 42; }\n", encoding="utf-8")
        header = source / "Placeholder.h"
        header.write_text("#ifndef PLACEHOLDER_H\n#define PLACEHOLDER_H\n#endif\n", encoding="utf-8")
        rejects("Placeholder.h: empty implementation")
        header.write_text("#ifndef IMPLEMENTED_H\n#define IMPLEMENTED_H\n#define RESULT 42\n#endif\n", encoding="utf-8")
        assert check(fixture)[0]["State"] == "Mapped"
        (source / "Placeholder.py").write_text('"""Reserved for later."""\npass\n', encoding="utf-8")
        rejects("Placeholder.py: empty implementation")


if __name__ == "__main__":
    verify()
    print("Bootstrap component definitions and placeholder rejection passed.")

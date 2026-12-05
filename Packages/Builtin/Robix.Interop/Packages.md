# Robix.Interop

Import Robix.Interop to use the standard C scalar aliases under Robix.Interop.CAbi. Use CLong and CUnsignedLong for C long and unsigned long. Their widths depend on the target. Use As for a checked integer conversion. Verify widths and alignments against the vendor header with StaticAssert, SizeOf, and AlignOf.

See the [C data model](../../../Specifications/Architecture/CDataModel.md) for the default ABI, explicit enum carriers, and extended floating-point interoperation.

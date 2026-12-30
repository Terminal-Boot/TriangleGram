# AstralPE release profile

Windows release binaries use Astral-PE 1.6.0 with the metadata cleanup profile in astral_release_profile.patch.

The profile runs TimestampWiper, RichHeaderWiper, ChecksumWiper and LinkerVersionInfoWiper. It corrects LinkerVersionInfoWiper to clear the two linker version bytes while preserving SizeOfCode.

Apply the patch in a clean Astral-PE 1.6.0 source directory, then run dotnet publish source/Astral-PE.csproj -c Release -o release-cleanup-bin. Use the resulting tool after linking TriangleGram.exe and before creating ZIP files, signing update packages and calculating checksums.

Release checks compare every executable byte outside the metadata fields against the original binary. Code, imports, resources, section permissions and update verification keys must be unchanged. The version resource must still match the release version.

Astral-PE upstream source and its MIT license are available at https://github.com/DosX-dev/Astral-PE. Preserve the upstream copyright and license in the tool's source distribution.

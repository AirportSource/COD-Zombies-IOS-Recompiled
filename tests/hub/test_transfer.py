"""Check the Android transfer parser with a JDK, offline and without a device."""
import hashlib
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
payload = "0123456789ABCDEF0123"
checksum = hashlib.sha256(("CODZ/check/2/" + payload).encode()).hexdigest()[:4].upper()
proof = hashlib.sha256(("CODZ/proof/2/" + payload).encode()).hexdigest()
code = "HUB-" + "-".join((payload + checksum)[i:i+4] for i in range(0, 24, 4))
test = """
package org.codex.codz.nativearm32;
import java.util.Locale;
class TransferTest {
    public static void main(String[] args) {
        String code = args[0], expected = args[1];
        if (!expected.equals(HubCode.proof(code))) throw new AssertionError("proof");
        if (!expected.equals(HubCode.proof(" " + code.toLowerCase(Locale.ROOT) + " ")))
            throw new AssertionError("normalization");
        String wrong = code.substring(0, code.length()-1) + (code.endsWith("0") ? "1" : "0");
        for (String input: new String[]{"", "ordinary text", wrong, code+"x", code.substring(4),
                "0123-4567-89AB-CDEF-0123", code.replace("-", ""), expected}) {
            if (HubCode.proof(input) != null) throw new AssertionError("invalid input accepted");
        }
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    source = Path(tmp) / "TransferTest.java"
    source.write_text(test, encoding="utf-8")
    subprocess.run(["javac", "-d", tmp, root / "src/android/java/HubCode.java", source], check=True)
    subprocess.run(["java", "-cp", tmp, "org.codex.codz.nativearm32.TransferTest", code, proof], check=True)
print("Android checked transfer and local rejection passed")

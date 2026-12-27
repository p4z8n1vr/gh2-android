import java.io.OutputStream;
import java.security.MessageDigest;
import java.util.HexFormat;
import java.util.jar.JarFile;

/** Check APK v1 signatures on every payload entry, including META-INF resources. */
class VerifyJar {
    public static void main(String[] args) throws Exception {
        var sha256 = MessageDigest.getInstance("SHA-256");
        int checked = 0;
        try (var jar = new JarFile(args[0], true)) {
            var entries = jar.entries();
            while (entries.hasMoreElements()) {
                var entry = entries.nextElement();
                var name = entry.getName();
                if (entry.isDirectory() || name.equals(JarFile.MANIFEST_NAME)
                        || name.matches("META-INF/[^/]+\\.(SF|RSA|DSA|EC)")) {
                    continue;
                }
                // JarFile verifies the digest and populates signers only after EOF.
                try (var input = jar.getInputStream(entry)) {
                    input.transferTo(OutputStream.nullOutputStream());
                }
                var signers = entry.getCodeSigners();
                if (signers == null || signers.length != 1) {
                    throw new SecurityException("Expected one v1 signer for " + name);
                }
                var cert = signers[0].getSignerCertPath().getCertificates().get(0);
                var fingerprint = HexFormat.of().formatHex(sha256.digest(cert.getEncoded()));
                if (!fingerprint.equalsIgnoreCase(args[1])) {
                    throw new SecurityException("APK and JAR signer mismatch for " + name);
                }
                checked++;
            }
        }
        if (checked == 0) throw new SecurityException("Empty APK");
        System.out.println("Verified v1 signature and matching APK signer on " + checked + " entries");
    }
}

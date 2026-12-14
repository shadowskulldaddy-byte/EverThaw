package com.everthaw.server;

import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.security.SecureRandom;
import java.security.spec.InvalidKeySpecException;
import java.util.Base64;
import javax.crypto.SecretKeyFactory;
import javax.crypto.spec.PBEKeySpec;

/**
 * Password hashing: PBKDF2-HMAC-SHA256 with a fresh 16-byte random salt per
 * account. Plaintext passwords are never stored or logged.
 *
 * <p>Stored form (in the data file): base64 salt, base64 hash, and the
 * iteration count used, so the cost can be raised later without breaking
 * existing accounts.
 */
public final class Passwords {

    public static final int ITERATIONS = 210_000;
    private static final int SALT_BYTES = 16;
    private static final int KEY_BITS = 256;
    private static final SecureRandom RANDOM = new SecureRandom();

    private Passwords() {
    }

    /** Salt + hash + iterations for one account, base64-encoded. */
    public record Stored(String saltBase64, String hashBase64, int iterations) {
    }

    public static Stored hash(char[] password) {
        byte[] salt = new byte[SALT_BYTES];
        RANDOM.nextBytes(salt);
        byte[] derived = derive(password, salt, ITERATIONS);
        return new Stored(
                Base64.getEncoder().encodeToString(salt),
                Base64.getEncoder().encodeToString(derived),
                ITERATIONS);
    }

    public static boolean verify(char[] password, Stored stored) {
        byte[] salt = Base64.getDecoder().decode(stored.saltBase64());
        byte[] expected = Base64.getDecoder().decode(stored.hashBase64());
        byte[] actual = derive(password, salt, stored.iterations());
        return MessageDigest.isEqual(expected, actual); // constant-time
    }

    /**
     * Burn the same PBKDF2 work for a username that does not exist, so login
     * timing does not reveal which usernames are registered.
     */
    public static void verifyDummy(char[] password) {
        derive(password, new byte[SALT_BYTES], ITERATIONS);
    }

    private static byte[] derive(char[] password, byte[] salt, int iterations) {
        PBEKeySpec spec = new PBEKeySpec(password, salt, iterations, KEY_BITS);
        try {
            return SecretKeyFactory.getInstance("PBKDF2WithHmacSHA256")
                    .generateSecret(spec).getEncoded();
        } catch (NoSuchAlgorithmException | InvalidKeySpecException e) {
            // PBKDF2WithHmacSHA256 is required to exist in every Java 17 runtime.
            throw new IllegalStateException("PBKDF2WithHmacSHA256 unavailable", e);
        } finally {
            spec.clearPassword();
        }
    }
}

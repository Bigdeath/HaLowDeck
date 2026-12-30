const std = @import("std");
const Ed25519 = std.crypto.sign.Ed25519;
export fn jw_verify_ed25519(pub_bytes: *const [32]u8, sig_bytes: *const [64]u8, message: [*]const u8, len: usize) c_int {
    if (len > 4096) return 0;
    const pk = Ed25519.PublicKey.fromBytes(pub_bytes.*) catch return 0;
    const sig = Ed25519.Signature.fromBytes(sig_bytes.*);
    sig.verify(message[0..len], pk) catch return 0;
    return 1;
}

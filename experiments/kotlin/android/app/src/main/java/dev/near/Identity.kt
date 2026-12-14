package dev.near

import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import java.security.*
import javax.net.ssl.*

fun identity(): Array<KeyManager> {
    val store = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
    if (!store.containsAlias("near")) {
        val spec = KeyGenParameterSpec.Builder("near", KeyProperties.PURPOSE_SIGN or KeyProperties.PURPOSE_VERIFY)
            .setDigests(KeyProperties.DIGEST_SHA256, KeyProperties.DIGEST_SHA384, KeyProperties.DIGEST_SHA512)
            .setAlgorithmParameterSpec(java.security.spec.ECGenParameterSpec("secp256r1")).build()
        KeyPairGenerator.getInstance("EC","AndroidKeyStore").apply {
            initialize(spec)
            generateKeyPair()
        }
    }
    return KeyManagerFactory.getInstance(KeyManagerFactory.getDefaultAlgorithm()).apply {
        init(store,null)
    }.keyManagers
}

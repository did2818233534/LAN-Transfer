package dev.near

import java.io.*
import java.net.*
import java.security.*
import java.security.cert.X509Certificate
import javax.crypto.*
import javax.crypto.spec.*
import javax.net.ssl.*
import org.json.JSONObject as Msg

fun uid() = java.util.UUID.randomUUID().toString().replace("-", "")
fun valid(id: String) = id.matches(Regex("[a-f0-9]{32}"))
fun local(a: InetAddress) = a is Inet4Address && (a.isSiteLocalAddress || a.isLoopbackAddress)
private fun ByteArray.hex() = joinToString("") { "%02x".format(it) }

// The application verifies a password proof bound to the TLS leaf certificate
// before dispatching any messages. Public CA validation is not used.
class Wire {
    @Volatile private var listener: SSLServerSocket? = null
    @Volatile private var socket: SSLSocket? = null
    @Volatile private var closed = false
    private lateinit var input: DataInputStream
    private lateinit var output: DataOutputStream
    var peer = ""
        private set

    fun close() {
        closed = true
        runCatching { listener?.close() }
        runCatching { socket?.close() }
    }
    @Synchronized fun send(data: ByteArray) {
        require(data.size in 1..1048576)
        output.writeInt(data.size)
        output.write(data)
        output.flush()
    }
    fun send(m: Msg) = send(m.toString().toByteArray())
    fun read(): ByteArray {
        val n = input.readInt()
        require(n in 1..1048576)
        return ByteArray(n).also { input.readFully(it) }
    }
    fun connect(ip: String, password: String, me: String, keys: Array<KeyManager>?) {
        val host = ip.isBlank()
        val trust = object: X509TrustManager {
            override fun checkClientTrusted(chain: Array<X509Certificate>, auth: String) = Unit
            override fun checkServerTrusted(chain: Array<X509Certificate>, auth: String) = Unit
            override fun getAcceptedIssuers() = emptyArray<X509Certificate>()
        }
        val ctx = SSLContext.getInstance("TLS")
        ctx.init(keys, arrayOf(trust), SecureRandom())
        val s = if (host) {
            val l = ctx.serverSocketFactory.createServerSocket(43721, 1, InetAddress.getByName("0.0.0.0")) as SSLServerSocket
            listener = l
            l.use { check(!closed); it.accept() as SSLSocket }
        } else {
            require(ip.matches(Regex("[0-9.]+")))
            val a = InetAddress.getByName(ip)
            require(local(a))
            (ctx.socketFactory.createSocket() as SSLSocket).also {
                socket = it
                it.connect(InetSocketAddress(a, 43721), 7000)
            }
        }
        socket = s
        check(!closed && local(s.inetAddress))
        s.enabledProtocols = arrayOf("TLSv1.3")
        s.soTimeout = 15000
        s.startHandshake()
        val leaf = if (host) s.session.localCertificates[0] else s.session.peerCertificates[0]
        val cert = MessageDigest.getInstance("SHA-256").digest(leaf.encoded).hex()
        input = DataInputStream(s.inputStream.buffered())
        output = DataOutputStream(s.outputStream.buffered())
        fun receive() = Msg(String(read(), Charsets.UTF_8))
        val nonce: String
        val server: String
        val client: String
        if (host) {
            nonce = uid()
            server = me
            send(Msg().put("op","hello").put("id",me).put("nonce",nonce))
        } else {
            val hello = receive()
            require(hello.getString("op") == "hello")
            nonce = hello.getString("nonce")
            server = hello.getString("id")
            require(valid(server) && valid(nonce))
        }
        val key = SecretKeyFactory.getInstance("PBKDF2WithHmacSHA256")
            .generateSecret(PBEKeySpec(password.toCharArray(), nonce.toByteArray(), 210000, 256))
        val auth = if (host) receive() else null
        client = auth?.getString("id") ?: me
        require(valid(client) && client != server)
        fun proof(role: String): String {
            val mac = Mac.getInstance("HmacSHA256")
            mac.init(SecretKeySpec(key.encoded,"HmacSHA256"))
            return mac.doFinal("$role:$server:$client:$cert".toByteArray()).hex()
        }
        fun confirm(op: String, role: String) =
            send(Msg().put("op",op).put("id",me).put("proof",proof(role)))
        if (!host) confirm("auth","C")
        val reply = auth ?: receive()
        require(reply.getString("op") == (if(host) "auth" else "ok"))
        require(reply.getString("id") == (if(host) client else server))
        require(MessageDigest.isEqual(reply.getString("proof").toByteArray(),
            proof(if(host) "C" else "S").toByteArray())) { "密码不一致" }
        if (host) confirm("ok","S")
        s.soTimeout = 0
        peer = if(host) client else server
    }
}

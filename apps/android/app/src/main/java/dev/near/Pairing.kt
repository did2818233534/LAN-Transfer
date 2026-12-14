package dev.near

import android.app.Activity
import android.app.AlertDialog
import android.content.Context
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.text.InputType
import android.util.Base64
import android.view.View
import android.view.WindowManager
import android.widget.*
import java.security.KeyStore
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec
import org.json.JSONObject

private class CodeStore(context: Context) {
    private val prefs = context.getSharedPreferences("pairing", Context.MODE_PRIVATE)
    private val alias = "lan-transfer-code"
    val saved get() = prefs.contains("encrypted")
    private fun key(): SecretKey {
        val store = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
        (store.getKey(alias, null) as? SecretKey)?.let { return it }
        val spec = KeyGenParameterSpec.Builder(alias, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
            .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build()
        return KeyGenerator.getInstance("AES", "AndroidKeyStore").apply { init(spec) }.generateKey()
    }
    fun save(code: String) {
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.ENCRYPT_MODE, key())
        check(cipher.iv.size == 12)
        val bytes = cipher.iv + cipher.doFinal(code.toByteArray())
        check(prefs.edit().putString("encrypted", Base64.encodeToString(bytes, Base64.NO_WRAP)).commit())
    }
    fun load(): String {
        val bytes = Base64.decode(prefs.getString("encrypted", ""), Base64.NO_WRAP)
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.DECRYPT_MODE, key(), GCMParameterSpec(128, bytes, 0, 12))
        return String(cipher.doFinal(bytes, 12, bytes.size - 12), Charsets.UTF_8)
    }
}

class Pairing(private val activity: Activity, private val native: Native) {
    private val store = CodeStore(activity)
    val saved get() = store.saved
    fun connect(ip: String = "") {
        if (!saved) return edit(ip)
        val code = runCatching { store.load() }.getOrElse {
            Toast.makeText(activity, "无法读取配对码，请重新设置", Toast.LENGTH_SHORT).show()
            return edit(ip)
        }
        native.submit(JSONObject().put("op","pair").put("password",code).put("ip",ip))
    }
    fun menu(anchor: View) = PopupMenu(activity, anchor).apply {
        menu.add(if (saved) "更换配对码" else "设置配对码").setOnMenuItemClickListener { edit(); true }
        if (native.last?.optBoolean("active") != true)
            menu.add("手动连接").setOnMenuItemClickListener {
                val ip = EditText(activity).apply { hint = "对端 IP"; isSingleLine = true }
                AlertDialog.Builder(activity).setTitle("本机 " + addresses().joinToString()).setView(ip)
                    .setPositiveButton("连接") { _,_ -> connect(ip.text.toString().trim()) }
                    .setNegativeButton("取消",null).show()
                true
            }
    }.show()
    fun edit(ip: String = "") = with(activity) {
        val input = EditText(this).apply {
            hint = "各设备输入相同配对码（8–128 字节）"
            textSize = 15f
            isSingleLine = true
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD
            isSaveEnabled = false
        }
        val area = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(20),dp(10),dp(20),0)
            if (native.last?.optBoolean("active") == true) addView(label("更换后将断开当前连接",13))
            val pending = native.last?.optInt("pending") ?: 0
            if (pending > 0) addView(label("首台连接设备会收到 $pending 条离线消息",13))
            addView(input)
        }
        val dialog = AlertDialog.Builder(this).setTitle(if (saved) "更换配对码" else "设置配对码")
            .setView(area).setPositiveButton("保存并配对",null).setNegativeButton("取消",null).show()
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener {
            val code = input.text.toString()
            if (code.isBlank() || code.toByteArray().size !in 8..128) {
                input.error = "请输入 8–128 字节的配对码"
            } else if (runCatching { store.save(code) }.isFailure) {
                input.error = "无法保存到系统密钥库"
            } else {
                dialog.dismiss()
                connect(ip)
            }
        }
        input.requestFocus()
        dialog.window?.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE)
        Unit
    }
}

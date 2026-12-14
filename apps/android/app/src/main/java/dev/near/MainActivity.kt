package dev.near

import android.app.*
import android.os.Bundle
import android.view.*
import android.widget.*
import android.content.*
import android.graphics.Color
import android.text.InputType
import java.util.concurrent.Executors
import org.json.JSONObject as Msg

class MainActivity: Activity() {
    private val native by lazy { Native.get(this) }
    private val files by lazy { Attachments(applicationContext,native) }
    private val adapter by lazy { ChatAdapter(this) }
    private val io=Executors.newSingleThreadExecutor()
    private lateinit var status:TextView
    private lateinit var chat:ListView
    private lateinit var tools:LinearLayout
    private lateinit var compose:LinearLayout
    private lateinit var older:TextView
    private var exports=listOf<Msg>()
    private fun toast(s:String) = runOnUiThread { Toast.makeText(this,s,Toast.LENGTH_SHORT).show() }
    private fun send(op:String,id:String="") = native.submit(Msg().put("op",op).put("id",id))
    private fun bar()=LinearLayout(this).apply {
        gravity=Gravity.CENTER_VERTICAL
        setPadding(dp(12),dp(8),dp(12),dp(8))
    }
    override fun onCreate(state:Bundle?) {
        super.onCreate(state)
        val root=LinearLayout(this).apply {
            orientation=LinearLayout.VERTICAL
            setBackgroundColor(Color.parseColor("#EFF4F4"))
            setOnApplyWindowInsetsListener { v,w ->
                v.setPadding(0,w.systemWindowInsetTop,0,w.systemWindowInsetBottom);w
            }
        }
        status=label("正在读取记录",13,"#34716B")
        val heading=LinearLayout(this).apply {
            orientation=LinearLayout.VERTICAL
            addView(label("近传   NEAR",22).apply { setTypeface(typeface,1) })
            addView(status)
        }
        root.addView(bar().apply {
            add(heading,1f)
            add(pill("配对") { pairing() })
        })
        older=label("查看更早的消息",13).apply {
            gravity=Gravity.CENTER;visibility=View.GONE;setOnClickListener { send("older") }
        }
        root.addView(older)
        chat=ListView(this).apply {
            divider=null;adapter=this@MainActivity.adapter
            setOnItemLongClickListener { _,_,i,_ -> toggle(i);true }
            setOnItemClickListener { _,_,i,_ ->
                val m=this@MainActivity.adapter.rows[i]
                when {
                    this@MainActivity.adapter.selected.isNotEmpty() -> toggle(i)
                    m.has("progress") -> send("cancel",m.getString("id"))
                    m.optString("name").isEmpty() -> {
                        getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText("近传",m.optString("text")))
                        toast("文本已复制")
                    }
                    !m.has("source") -> send("get",m.getString("id"))
                    else -> { exports=listOf(m); export() }
                }
            }
        }
        root.addView(chat,LinearLayout.LayoutParams(-1,0,1f))
        root.addView(label("  长按多选 · 点击文件接收或另存为",12,"#557575"))
        tools=bar().apply {
            add(pill("发回"){ multi("forward") })
            add(pill("另存为"){ exports=chosen();export() },gap=6)
            add(pill("删除"){ AlertDialog.Builder(this@MainActivity).setMessage("删除本机所选消息及私有副本？")
                .setPositiveButton("删除"){_,_->multi("delete")}.setNegativeButton("取消",null).show() },gap=6)
            add(pill("完成"){ clear() },gap=6);visibility=View.GONE
        }
        root.addView(tools)
        val text=EditText(this).apply {
            hint="输入消息";maxLines=5;background=panel("#FFFFFF")
            setPadding(dp(12),dp(8),dp(12),dp(8))
        }
        compose=bar().apply {
            add(pill("＋"){ startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                type="*/*";addCategory(Intent.CATEGORY_OPENABLE)
                putExtra(Intent.EXTRA_LOCAL_ONLY,true)
                putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true)
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)
            },1) })
            add(text,1f,8)
            add(pill("发送"){
                val s=text.text.toString()
                if(s.isNotEmpty() && s.toByteArray().size<=65536) {
                    native.submit(Msg().put("op","post").put("text",s));text.setText("")
                } else toast("请输入 64 KiB 以内的消息")
            },gap=8)
        }
        root.addView(compose)
        setContentView(root)
        native.display={ render(it) }
        native.last?.let(::render)
    }
    private fun render(m:Msg) {
        status.text=m.optString("status")
        val a=m.optJSONArray("rows")?:return
        chat.keepScreenOn=m.optBoolean("active")
        val prev=adapter.rows.lastOrNull()?.optString("id")
        val delta=a.length()-adapter.rows.size
        val first=chat.firstVisiblePosition
        adapter.rows.clear()
        for(i in 0 until a.length())adapter.rows.add(a.getJSONObject(i))
        older.visibility=if(m.optBoolean("older"))View.VISIBLE else View.GONE
        adapter.notifyDataSetChanged()
        if(prev!=adapter.rows.lastOrNull()?.optString("id"))chat.setSelection(a.length()-1)
        else if(delta>0)chat.setSelection(first+delta)
    }
    private fun toggle(i:Int){
        val id=adapter.rows[i].getString("id")
        if(!adapter.selected.add(id))adapter.selected.remove(id)
        val show=adapter.selected.isNotEmpty()
        tools.visibility=if(show)View.VISIBLE else View.GONE
        compose.visibility=if(show)View.GONE else View.VISIBLE
        adapter.notifyDataSetChanged()
    }
    private fun chosen()=adapter.rows.filter { adapter.selected.contains(it.getString("id")) }
    private fun clear(){
        adapter.selected.clear();tools.visibility=View.GONE;compose.visibility=View.VISIBLE
        adapter.notifyDataSetChanged()
    }
    private fun multi(op:String){ chosen().forEach { send(op,it.getString("id")) };clear() }
    private fun export(){startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).putExtra(Intent.EXTRA_LOCAL_ONLY,true),2)}
    override fun onActivityResult(code:Int,result:Int,data:Intent?) {
        super.onActivityResult(code,result,data)
        if(result!=RESULT_OK||data==null)return
        if(code==1){
            val batch=data.clipData
            val uris=if(batch==null)listOfNotNull(data.data) else (0 until batch.itemCount).map { batch.getItemAt(it).uri }
            io.execute { uris.forEach { uri-> runCatching { files.add(uri) }.onFailure { toast(it.message?:"读取失败") } } }
        } else if(code==2) {
            val tree=data.data?:return
            val todo=exports;clear()
            io.execute {
                val failed=todo.filter { runCatching { files.export(tree,it) }.isFailure }
                toast("已导出 ${todo.size-failed.size} 项"+if(failed.isEmpty())"" else "，失败或未接收 ${failed.size} 项")
            }
        }
    }
    private fun pairing(){
        val ip=EditText(this).apply { hint="对端 IP（可选）";isSingleLine=true }
        val pass=EditText(this).apply {
            hint="双方相同的密码，至少 8 字节";isSingleLine=true
            inputType=InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD
        }
        val v=LinearLayout(this).apply {
            orientation=LinearLayout.VERTICAL;setPadding(dp(20),dp(10),dp(20),0)
            addView(label("两端输入相同的密码，自动查找并连接。\n连接后投递 ${native.last?.optInt("pending")?:0} 条离线消息。"))
            addView(pass)
            val details=label("本机 "+addresses().joinToString(),13)
            ip.visibility=View.GONE
            details.visibility=View.GONE
            addView(label("更多选项 · 手动连接",14,"#11665F").apply {
                setPadding(0,dp(12),0,dp(12))
                setOnClickListener {
                    ip.visibility=if(ip.visibility==View.GONE)View.VISIBLE else View.GONE
                    details.visibility=ip.visibility
                    if(ip.visibility==View.GONE)ip.setText("")
                }
            })
            addView(details)
            addView(ip)
        }
        AlertDialog.Builder(this).setTitle("局域网配对").setView(v)
            .setPositiveButton("开始配对"){_,_->
                status.text="正在配对…"
                native.submit(Msg().put("op","pair").put("ip",ip.text.toString().trim()).put("password",pass.text.toString()))
            }.setNeutralButton("断开"){_,_->send("stop")}.setNegativeButton("取消",null).show()
    }
    override fun onDestroy() { native.display=null;io.shutdown();super.onDestroy() }
}

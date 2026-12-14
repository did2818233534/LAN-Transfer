package dev.near

import android.os.Bundle
import android.widget.ListView

/** Anchor the first visible bubble even when earlier rows are inserted. */
data class ChatPosition(val id:String, val offset:Int, val selected:Set<String>) {
    fun save(out:Bundle) {
        out.putString("anchorId",id)
        out.putInt("anchorOffset",offset)
        out.putStringArrayList("selected",ArrayList(selected))
    }

    fun restore(chat:ListView,adapter:ChatAdapter) {
        val index=adapter.rows.indexOfFirst { it.optString("id")==id }
        if(index>=0) chat.setSelectionFromTop(index,offset)
        else chat.setSelection(adapter.count-1)
    }

    companion object {
        fun read(state:Bundle):ChatPosition? {
            val id=state.getString("anchorId") ?: return null
            return ChatPosition(id,state.getInt("anchorOffset"),
                state.getStringArrayList("selected").orEmpty().toSet())
        }

        fun capture(chat:ListView,adapter:ChatAdapter):ChatPosition? {
            val row=adapter.rows.getOrNull(chat.firstVisiblePosition) ?: return null
            val top=chat.getChildAt(0)?.top ?: return null
            return ChatPosition(row.getString("id"),top-chat.paddingTop,adapter.selected)
        }
    }
}

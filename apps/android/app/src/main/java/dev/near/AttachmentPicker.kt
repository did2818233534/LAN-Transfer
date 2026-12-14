package dev.near

import android.app.Activity
import android.content.ActivityNotFoundException
import android.content.Intent
import android.content.pm.ApplicationInfo
import android.content.pm.PackageManager
import android.os.Build
import android.provider.MediaStore
import android.widget.Toast

private fun Activity.builtIn(intent:Intent) =
    packageManager.queryIntentActivities(intent,PackageManager.MATCH_DEFAULT_ONLY)
        .map { it.activityInfo }
        .filter { it.exported && it.applicationInfo.flags and
            (ApplicationInfo.FLAG_SYSTEM or ApplicationInfo.FLAG_UPDATED_SYSTEM_APP) != 0 }

private fun Activity.vendorPicker(images:Boolean):Intent? {
    val pick = if (images) Intent(Intent.ACTION_PICK).setType("image/*")
        else Intent(Intent.ACTION_GET_CONTENT).setType("*/*").addCategory(Intent.CATEGORY_OPENABLE)
    // Match general file managers separately from media-only handlers and DocumentsUI.
    val files = builtIn(Intent(Intent.ACTION_GET_CONTENT).setType("application/zip"))
        .map { it.packageName }.toSet()
    val candidates = builtIn(pick)
    val target = if (images) {
        val galleries = packageManager.queryIntentActivities(
            Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_APP_GALLERY),0
        ).map { it.activityInfo.packageName }
        // Some OEMs distribute their gallery as an ordinary updatable app.
        val advertised = packageManager.queryIntentActivities(pick,PackageManager.MATCH_DEFAULT_ONLY)
            .map { it.activityInfo }.filter { it.exported && it.packageName in galleries }
        candidates.firstOrNull { it.packageName in galleries }
            ?: advertised.singleOrNull()
            ?: candidates.firstOrNull { it.packageName !in files }
    } else {
        val documents = builtIn(Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*")
            .addCategory(Intent.CATEGORY_OPENABLE)).map { it.packageName }
        candidates.firstOrNull { it.packageName in files && it.packageName !in documents }
    } ?: return null
    return pick.setClassName(target.packageName,target.name)
}

fun Activity.pickAttachment(images:Boolean,systemOnly:Boolean=false,avatar:Boolean=false) {
    val choices = buildList {
        if (!systemOnly) vendorPicker(images)?.let { add(it) }
        if (images && Build.VERSION.SDK_INT >= 33) {
            add(Intent(MediaStore.ACTION_PICK_IMAGES).setType("image/*")
                .apply { if(!avatar) putExtra(MediaStore.EXTRA_PICK_IMAGES_MAX,MediaStore.getPickImagesMaxLimit()) })
        }
        add(Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
            .setType(if (images) "image/*" else "*/*"))
    }
    for (intent in choices) {
        intent.putExtra(Intent.EXTRA_LOCAL_ONLY,true)
            .putExtra(Intent.EXTRA_ALLOW_MULTIPLE,!avatar)
            .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)
        try {
            startActivityForResult(intent,if(avatar) 4 else if(systemOnly) 3 else 1)
            return
        } catch (_:ActivityNotFoundException) {
            continue
        } catch (_:SecurityException) {
            continue
        }
    }
    Toast.makeText(this,"没有可用的选择器",Toast.LENGTH_SHORT).show()
}

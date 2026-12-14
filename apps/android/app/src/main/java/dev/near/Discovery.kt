package dev.near

import java.net.*

fun addresses() = runCatching {
    NetworkInterface.getNetworkInterfaces().toList().flatMap { it.inetAddresses.toList() }
        .filter { it is Inet4Address && it.isSiteLocalAddress }.mapNotNull { it.hostAddress }
}.getOrDefault(emptyList())

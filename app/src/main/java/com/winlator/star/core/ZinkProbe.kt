package com.winlator.star.core

import android.content.Context
import android.util.Log
import java.io.File
import java.util.concurrent.TimeUnit

object ZinkProbe {
    private const val TAG = "ZinkProbe"
    private const val BINARY = "libzinkprobe.so"
    private const val TIMEOUT_MS = 20000L
    private val ENV_PREFIXES = arrayOf("VK_", "ADRENOTOOLS_", "WRAPPER_", "MESA_", "TU_", "ZINK_", "HOME", "TMPDIR")
    private val cache = HashMap<String, String>()

    @JvmStatic
    fun zinkBlocker(context: Context, imageFsRoot: String, envVars: EnvVars): String? {
        if (!envVars.has("VK_ICD_FILENAMES")) return null
        val binary = File(AppUtils.getNativeLibDir(context), BINARY)
        if (!binary.canExecute()) return null
        val ldPath = envVars.get("LD_LIBRARY_PATH").ifEmpty { imageFsRoot + "/usr/lib:/system/lib64" }
        val key = envVars.get("VK_ICD_FILENAMES") + "|" + envVars.get("ADRENOTOOLS_DRIVER_PATH") + "|" +
                envVars.get("ADRENOTOOLS_DRIVER_NAME") + "|" + ldPath + "|" + binary.lastModified()
        synchronized(cache) { cache[key]?.let { return it.ifEmpty { null } } }
        val blocker = runProbe(context, binary, imageFsRoot, envVars, ldPath)
        synchronized(cache) { cache[key] = blocker ?: "" }
        return blocker
    }

    private fun runProbe(context: Context, binary: File, imageFsRoot: String, envVars: EnvVars, ldPath: String): String? {
        val env = LinkedHashMap<String, String>()
        for (name in envVars) {
            for (prefix in ENV_PREFIXES) {
                if (name.startsWith(prefix)) {
                    env[name] = envVars.get(name)
                    break
                }
            }
        }
        env.remove("VK_INSTANCE_LAYERS")
        env.remove("VK_LOADER_DEBUG")
        env["PATH"] = "/system/bin"
        env["LD_LIBRARY_PATH"] = ldPath
        env.putIfAbsent("HOME", imageFsRoot + "/home/xuser")
        env.putIfAbsent("TMPDIR", context.cacheDir.absolutePath)
        return try {
            val pb = ProcessBuilder(binary.absolutePath).redirectErrorStream(true)
            pb.environment().clear()
            pb.environment().putAll(env)
            val proc = pb.start()
            if (!proc.waitFor(TIMEOUT_MS, TimeUnit.MILLISECONDS)) {
                proc.destroyForcibly()
                "the Vulkan probe timed out"
            } else {
                verdict(proc.exitValue(), proc.inputStream.bufferedReader().readLines().map { it.trim() }.filter { it.isNotEmpty() })
            }
        } catch (e: Exception) {
            "the Vulkan probe could not start: " + e.message
        }
    }

    private fun verdict(code: Int, lines: List<String>): String? {
        val blocker = when {
            lines.isEmpty() -> "the Vulkan probe exited with code $code and no output"
            lines.contains("ok") -> null
            lines.contains("nullDescriptor") -> "zink needs the nullDescriptor feature of robustness2, which this device's Vulkan driver does not provide"
            lines.contains("logicOp") -> "zink needs the logicOp feature, which this device's Vulkan driver does not provide"
            lines.contains("customBorderColors") -> "zink needs custom border colors, which this device's Vulkan driver does not provide"
            lines.contains("lineRasterization") -> "zink needs line rasterization, which this device's Vulkan driver does not provide"
            lines.contains("no-device-create") -> "the Vulkan device could not be created with the features zink needs"
            lines.contains("no-device") -> "no Vulkan device is reachable through the guest's driver chain"
            lines.contains("no-instance") -> "Vulkan instance creation failed through the guest's driver chain"
            lines.contains("no-loader") -> "the bundled Vulkan loader did not start"
            lines.contains("no-features2") -> "the driver does not expose vkGetPhysicalDeviceFeatures2"
            else -> "the Vulkan probe exited with code $code: " + lines.joinToString(" ")
        }
        if (blocker == null) Log.i(TAG, "zink usable through the guest's Vulkan chain")
        else Log.i(TAG, blocker)
        return blocker
    }
}

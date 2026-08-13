package com.igod.memtool

import android.annotation.SuppressLint
import android.os.Bundle
import android.webkit.JavascriptInterface
import android.webkit.WebSettings
import android.webkit.WebView
import androidx.appcompat.app.AppCompatActivity
import org.json.JSONObject
import kotlin.concurrent.thread

class MainActivity : AppCompatActivity() {

    private lateinit var webView: WebView

    @SuppressLint("SetJavaScriptEnabled")
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        webView = findViewById(R.id.webview)
        val settings: WebSettings = webView.settings
        settings.javaScriptEnabled = true
        settings.domStorageEnabled = true
        settings.allowFileAccess = true

        webView.addJavascriptInterface(JSBridge(), "Android")
        webView.webChromeClient = android.webkit.WebChromeClient()
        webView.loadUrl("file:///android_asset/ui/index.html")
    }

    inner class JSBridge {
        @JavascriptInterface
        fun exec(command: String) {
            thread {
                val result = socketCommand(command)
                val safeResult = JSONObject.quote(result)
                runOnUiThread {
                    webView.evaluateJavascript("window.onResult($safeResult)", null)
                }
            }
        }

        private fun socketCommand(cmd: String): String {
            return try {
                val socket = java.net.Socket("127.0.0.1", 27042)
                socket.soTimeout = 30000
                socket.getOutputStream().write((cmd + "\n").toByteArray())
                val response = socket.getInputStream().bufferedReader().readText()
                socket.close()
                response.trim()
            } catch (e: Exception) {
                "ERROR: ${e.message}"
            }
        }
    }
}

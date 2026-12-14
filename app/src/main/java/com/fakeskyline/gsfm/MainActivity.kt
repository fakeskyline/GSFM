package com.fakeskyline.gsfm

import android.app.Activity
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.graphics.Color
import android.opengl.GLES20
import android.opengl.GLSurfaceView
import android.opengl.Matrix
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.content.Intent
import android.net.Uri
import android.widget.Button
import android.widget.LinearLayout
import android.widget.SeekBar
import android.widget.TextView
import android.widget.Toast
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.FloatBuffer
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10
import kotlin.math.max
import kotlin.math.min

class MainActivity : Activity() {
    companion object { private const val PICK_MODEL = 4102 }
    private lateinit var renderer: SceneRenderer
    private lateinit var timelineLabel: TextView
    private lateinit var timelineSeekBar: SeekBar
    private var selectedActorId = 0
    private var currentTransform = floatArrayOf(0f, 0f, 0f, 0f, 0f, 0f, 1f, 1f, 1f)
    private var isPlaying = false
    private val playbackHandler = Handler(Looper.getMainLooper())
    private val playbackTask = object : Runnable {
        override fun run() {
            if (!isPlaying) return
            frame = if (frame >= 240) 0 else frame + 1
            timelineSeekBar.progress = frame
            updateTimeline()
            playbackHandler.postDelayed(this, 42L)
        }
    }
    private var actorCount = 1
    private var keyCount = 0
    private var frame = 0

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val prefs = getSharedPreferences("gsfm_scene", MODE_PRIVATE)
        actorCount = max(1, prefs.getInt("actors", 1))
        keyCount = prefs.getInt("keys", 0)
        NativeBridge.nativeSceneReset(24, 240)
        selectedActorId = NativeBridge.nativeSceneAddObject(1)
        repeat((actorCount - 1).coerceIn(0, 11)) {
            selectedActorId = NativeBridge.nativeSceneAddObject(1)
        }

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.rgb(19, 21, 25))
        }
        val header = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(14, 8, 10, 8)
            setBackgroundColor(Color.rgb(27, 30, 36))
        }
        header.addView(TextView(this).apply {
            text = "GSFM   /   Untitled Scene"
            textSize = 17f
            setTextColor(Color.WHITE)
            typeface = android.graphics.Typeface.create("sans-serif-medium", 0)
        }, LinearLayout.LayoutParams(0, -2, 1f))
        header.addView(button("Import MDL") {
            val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                addCategory(Intent.CATEGORY_OPENABLE)
                type = "*/*"
                putExtra(Intent.EXTRA_MIME_TYPES, arrayOf("application/octet-stream", "application/x-msdownload"))
            }
            startActivityForResult(intent, PICK_MODEL)
        })
        header.addView(button("Save") {
            prefs.edit().putInt("actors", actorCount).putInt("keys", keyCount).apply()
            Toast.makeText(this, "Scene state saved", Toast.LENGTH_SHORT).show()
        })
        root.addView(header)

        root.addView(TextView(this).apply {
            text = "3D VIEWPORT     •     DRAG TO ORBIT"
            textSize = 10f
            letterSpacing = .08f
            setTextColor(Color.rgb(166, 178, 194))
            setPadding(15, 9, 15, 9)
            setBackgroundColor(Color.rgb(23, 26, 31))
        })

        renderer = SceneRenderer(actorCount)
        val viewport = OrbitSurface(this).apply {
            setEGLContextClientVersion(2)
            setRenderer(renderer)
            renderMode = GLSurfaceView.RENDERMODE_CONTINUOUSLY
            setOnOrbitChanged { dx, dy -> renderer.orbit(dx, dy) }
        }
        root.addView(viewport, LinearLayout.LayoutParams(-1, 0, 1f))

        val panel = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(12, 8, 12, 10)
            setBackgroundColor(Color.rgb(27, 30, 36))
        }
        val top = LinearLayout(this).apply { gravity = Gravity.CENTER_VERTICAL }
        timelineLabel = TextView(this).apply {
            text = "TIMELINE     00:00  •  $keyCount keyframes"
            textSize = 12f
            setTextColor(Color.WHITE)
        }
        top.addView(timelineLabel, LinearLayout.LayoutParams(0, -2, 1f))
        top.addView(TextView(this).apply {
            text = "24 FPS"
            textSize = 11f
            setTextColor(Color.rgb(155, 166, 181))
        })
        panel.addView(top)

        timelineSeekBar = SeekBar(this).apply {
            max = 240
            setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                override fun onProgressChanged(bar: SeekBar?, value: Int, fromUser: Boolean) {
                    if (fromUser) { frame = value; updateTimeline() }
                }
                override fun onStartTrackingTouch(bar: SeekBar?) {}
                override fun onStopTrackingTouch(bar: SeekBar?) {}
            })
        }
        panel.addView(timelineSeekBar)

        val controls = LinearLayout(this).apply {
            gravity = Gravity.CENTER
        }
        controls.addView(button("+ Actor") {
            if (actorCount < 12) {
                selectedActorId = NativeBridge.nativeSceneAddObject(1)
                if (selectedActorId > 0) {
                    actorCount++
                    renderer.setActorCount(actorCount)
                    updateTimeline()
                }
            }
        }, LinearLayout.LayoutParams(0, 46, 1f))
        controls.addView(button("X−") { adjustSelectedActor(-0.25f) },
            LinearLayout.LayoutParams(0, 46, .65f))
        controls.addView(button("X+") { adjustSelectedActor(0.25f) },
            LinearLayout.LayoutParams(0, 46, .65f))
        controls.addView(button("◆ Keyframe") {
            if (selectedActorId > 0 &&
                NativeBridge.nativeSceneAddKeyframe(selectedActorId, frame, currentTransform)) {
                keyCount++
                updateTimeline()
                Toast.makeText(this, "Keyframe stored at frame $frame", Toast.LENGTH_SHORT).show()
            } else {
                Toast.makeText(this, "Could not add keyframe", Toast.LENGTH_SHORT).show()
            }
        }, LinearLayout.LayoutParams(0, 46, 1.2f))
        controls.addView(button("▶ Preview") {
            isPlaying = !isPlaying
            if (isPlaying) playbackHandler.post(playbackTask)
            else playbackHandler.removeCallbacks(playbackTask)
        }, LinearLayout.LayoutParams(0, 46, 1f))
        panel.addView(controls)
        root.addView(panel)
        setContentView(root)
        updateTimeline()
    }

    @Deprecated("Use the document picker result callback")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode != PICK_MODEL || resultCode != RESULT_OK) return
        val uri: Uri = data?.data ?: return
        try {
            val bytes = contentResolver.openInputStream(uri)?.use { input ->
                val output = java.io.ByteArrayOutputStream()
                val buffer = ByteArray(8192)
                var total = 0
                while (true) {
                    val count = input.read(buffer)
                    if (count < 0) break
                    total += count
                    require(total <= 64 * 1024 * 1024) { "Model exceeds 64 MiB import limit" }
                    output.write(buffer, 0, count)
                }
                output.toByteArray()
            } ?: error("Cannot read selected file")
            val report = NativeBridge.inspectMdl(bytes)
            Toast.makeText(this, report, Toast.LENGTH_LONG).show()
        } catch (error: Exception) {
            Toast.makeText(this, "MDL import failed: ${error.message}", Toast.LENGTH_LONG).show()
        }
    }

    private fun button(label: String, action: () -> Unit) = Button(this).apply {
        text = label
        textSize = 11f
        isAllCaps = false
        setTextColor(Color.WHITE)
        setOnClickListener { action() }
    }

    private fun adjustSelectedActor(deltaX: Float) {
        if (selectedActorId <= 0) return
        currentTransform[0] += deltaX
        NativeBridge.nativeSceneSetTransform(selectedActorId, currentTransform)
        renderer.setActorPosition(selectedActorId - 1, currentTransform[0],
            currentTransform[1] + 0.55f, currentTransform[2])
        updateTimelineLabel()
    }

    private fun updateTimeline() {
        if (selectedActorId > 0) {
            NativeBridge.nativeSceneGetTransform(selectedActorId, frame.toFloat())?.let {
                currentTransform = it
                renderer.setActorPosition(selectedActorId - 1, it[0], it[1] + 0.55f, it[2])
            }
        }
        updateTimelineLabel()
    }

    private fun updateTimelineLabel() {
        timelineLabel.text = "TIMELINE     %02d:%02d  •  %d keyframes  •  X %.2f".format(
            frame / 1440, frame / 24 % 60, keyCount, currentTransform[0]
        )
    }

    override fun onDestroy() {
        isPlaying = false
        playbackHandler.removeCallbacks(playbackTask)
        super.onDestroy()
    }
}

private class OrbitSurface(context: android.content.Context) : GLSurfaceView(context) {
    private var lastX = 0f
    private var lastY = 0f
    private var callback: ((Float, Float) -> Unit)? = null
    fun setOnOrbitChanged(action: (Float, Float) -> Unit) { callback = action }
    override fun onTouchEvent(event: MotionEvent): Boolean {
        when (event.action) {
            MotionEvent.ACTION_DOWN -> { lastX = event.x; lastY = event.y; return true }
            MotionEvent.ACTION_MOVE -> {
                val dx = event.x - lastX
                val dy = event.y - lastY
                lastX = event.x
                lastY = event.y
                callback?.invoke(dx, dy)
                return true
            }
        }
        return true
    }
}

private class SceneRenderer(initialActors: Int) : GLSurfaceView.Renderer {
    init { NativeBridge.nativeViewportSetActors(initialActors) }

    fun setActorCount(value: Int) {
        NativeBridge.nativeViewportSetActors(value)
    }

    fun setActorPosition(index: Int, x: Float, y: Float, z: Float) {
        NativeBridge.nativeViewportSetActorPosition(index, x, y, z)
    }

    fun orbit(dx: Float, dy: Float) {
        NativeBridge.nativeViewportOrbit(dx, dy)
    }

    override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
        NativeBridge.nativeViewportCreate()
    }

    override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
        NativeBridge.nativeViewportResize(width, height)
    }

    override fun onDrawFrame(gl: GL10?) {
        NativeBridge.nativeViewportDraw()
    }
}

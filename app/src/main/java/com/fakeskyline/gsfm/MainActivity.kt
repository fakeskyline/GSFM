package com.fakeskyline.gsfm

import android.app.Activity
import android.os.Bundle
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
    private var actorCount = 1
    private var keyCount = 0
    private var frame = 0

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val prefs = getSharedPreferences("gsfm_scene", MODE_PRIVATE)
        actorCount = max(1, prefs.getInt("actors", 1))
        keyCount = prefs.getInt("keys", 0)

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

        panel.addView(SeekBar(this).apply {
            max = 240
            setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                override fun onProgressChanged(bar: SeekBar?, value: Int, fromUser: Boolean) {
                    if (fromUser) { frame = value; updateTimeline() }
                }
                override fun onStartTrackingTouch(bar: SeekBar?) {}
                override fun onStopTrackingTouch(bar: SeekBar?) {}
            })
        })

        val controls = LinearLayout(this).apply {
            gravity = Gravity.CENTER
        }
        controls.addView(button("+ Actor") {
            actorCount = min(12, actorCount + 1)
            renderer.setActorCount(actorCount)
            Toast.makeText(this, "$actorCount scene actors", Toast.LENGTH_SHORT).show()
        }, LinearLayout.LayoutParams(0, 46, 1f))
        controls.addView(button("◆ Keyframe") {
            keyCount++
            updateTimeline()
            Toast.makeText(this, "Keyframe marker added", Toast.LENGTH_SHORT).show()
        }, LinearLayout.LayoutParams(0, 46, 1.2f))
        controls.addView(button("▶ Preview") {
            Toast.makeText(this, "Playback engine is part of the next milestone", Toast.LENGTH_SHORT).show()
        }, LinearLayout.LayoutParams(0, 46, 1f))
        panel.addView(controls)
        root.addView(panel)
        setContentView(root)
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

    private fun updateTimeline() {
        timelineLabel.text = "TIMELINE     %02d:%02d  •  %d keyframes".format(frame / 1440, frame / 24 % 60, keyCount)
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
    @Volatile private var actors = initialActors
    @Volatile private var yaw = 25f
    @Volatile private var pitch = 18f
    private var program = 0
    private lateinit var cube: FloatBuffer
    private lateinit var grid: FloatBuffer
    private val projection = FloatArray(16)
    private val view = FloatArray(16)
    private val model = FloatArray(16)
    private val mvp = FloatArray(16)
    private var positionHandle = 0
    private var colorHandle = 0
    private var matrixHandle = 0

    fun setActorCount(value: Int) { actors = value }
    fun orbit(dx: Float, dy: Float) {
        yaw += dx * .45f
        pitch = (pitch + dy * .35f).coerceIn(-65f, 65f)
    }

    override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
        GLES20.glClearColor(.075f, .085f, .105f, 1f)
        GLES20.glEnable(GLES20.GL_DEPTH_TEST)
        val vertex = "uniform mat4 uMvp; attribute vec3 aPosition; void main(){ gl_Position=uMvp*vec4(aPosition,1.0); }"
        val fragment = "precision mediump float; uniform vec4 uColor; void main(){ gl_FragColor=uColor; }"
        val vs = compile(GLES20.GL_VERTEX_SHADER, vertex)
        val fs = compile(GLES20.GL_FRAGMENT_SHADER, fragment)
        program = GLES20.glCreateProgram()
        GLES20.glAttachShader(program, vs)
        GLES20.glAttachShader(program, fs)
        GLES20.glLinkProgram(program)
        positionHandle = GLES20.glGetAttribLocation(program, "aPosition")
        colorHandle = GLES20.glGetUniformLocation(program, "uColor")
        matrixHandle = GLES20.glGetUniformLocation(program, "uMvp")
        cube = buffer(cubeVertices())
        grid = buffer(gridVertices())
    }

    override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
        GLES20.glViewport(0, 0, width, height)
        Matrix.perspectiveM(projection, 0, 48f, width.toFloat() / max(1, height), .1f, 100f)
    }

    override fun onDrawFrame(gl: GL10?) {
        GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT or GLES20.GL_DEPTH_BUFFER_BIT)
        Matrix.setLookAtM(view, 0, 0f, 3.2f, 7.5f, 0f, 0f, 0f, 0f, 1f, 0f)
        val orbit = FloatArray(16)
        Matrix.setRotateEulerM(orbit, 0, pitch, yaw, 0f)
        Matrix.multiplyMM(view, 0, view, 0, orbit, 0)
        GLES20.glUseProgram(program)
        draw(grid, GLES20.GL_LINES, 0f, 0f, 0f, .33f, .39f, .46f, 1f)
        for (i in 0 until actors.coerceIn(1, 12)) {
            val x = (i % 4 - 1.5f) * 1.35f
            val z = (i / 4) * -1.45f
            val c = if (i == 0) floatArrayOf(.28f, .68f, .98f, 1f) else floatArrayOf(.48f, .55f, .67f, 1f)
            draw(cube, GLES20.GL_TRIANGLES, x, .55f, z, c[0], c[1], c[2], c[3])
        }
        draw(buffer(floatArrayOf(-5f,.01f,0f, 5f,.01f,0f)), GLES20.GL_LINES, 0f,0f,0f, .85f,.28f,.28f,1f)
        draw(buffer(floatArrayOf(0f,.01f,-5f, 0f,.01f,5f)), GLES20.GL_LINES, 0f,0f,0f, .3f,.8f,.42f,1f)
    }

    private fun draw(data: FloatBuffer, mode: Int, x: Float, y: Float, z: Float,
                     r: Float, g: Float, b: Float, a: Float) {
        Matrix.setIdentityM(model, 0)
        Matrix.translateM(model, 0, x, y, z)
        val pv = FloatArray(16)
        Matrix.multiplyMM(pv, 0, projection, 0, view, 0)
        Matrix.multiplyMM(mvp, 0, pv, 0, model, 0)
        GLES20.glUniformMatrix4fv(matrixHandle, 1, false, mvp, 0)
        GLES20.glUniform4f(colorHandle, r, g, b, a)
        GLES20.glEnableVertexAttribArray(positionHandle)
        data.position(0)
        GLES20.glVertexAttribPointer(positionHandle, 3, GLES20.GL_FLOAT, false, 12, data)
        GLES20.glDrawArrays(mode, 0, data.limit() / 3)
        GLES20.glDisableVertexAttribArray(positionHandle)
    }

    private fun compile(type: Int, source: String): Int {
        val shader = GLES20.glCreateShader(type)
        GLES20.glShaderSource(shader, source)
        GLES20.glCompileShader(shader)
        return shader
    }

    private fun buffer(values: FloatArray): FloatBuffer =
        ByteBuffer.allocateDirect(values.size * 4).order(ByteOrder.nativeOrder()).asFloatBuffer().apply { put(values); position(0) }

    private fun gridVertices(): FloatArray {
        val v = ArrayList<Float>()
        for (i in -10..10) {
            val p = i * .5f
            v.addAll(listOf(p, 0f, -5f, p, 0f, 5f, -5f, 0f, p, 5f, 0f, p))
        }
        return v.toFloatArray()
    }

    private fun cubeVertices(): FloatArray {
        val p = floatArrayOf(
            -.5f,-.5f,.5f, .5f,-.5f,.5f, .5f,.5f,.5f, -.5f,.5f,.5f,
            .5f,-.5f,-.5f, -.5f,-.5f,-.5f, -.5f,.5f,-.5f, .5f,.5f,-.5f
        )
        val faces = intArrayOf(0,1,2,0,2,3, 4,5,6,4,6,7, 5,0,3,5,3,6, 1,4,7,1,7,2, 3,2,7,3,7,6, 5,4,1,5,1,0)
        return FloatArray(faces.size * 3).also { out ->
            faces.forEachIndexed { i, idx -> for (axis in 0..2) out[i * 3 + axis] = p[idx * 3 + axis] }
        }
    }
}

package com.fakeskyline.gsfm

import android.app.Activity
import android.app.AlertDialog
import android.graphics.Bitmap
import android.media.MediaCodec
import android.media.MediaCodecInfo
import android.media.MediaCodecList
import android.media.MediaFormat
import android.media.MediaMuxer
import android.os.Build
import android.view.PixelCopy
import java.io.File
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicInteger
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.graphics.Color
import android.opengl.GLSurfaceView
import android.view.Gravity
import android.view.MotionEvent
import android.content.Intent
import android.net.Uri
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.SeekBar
import android.widget.TextView
import android.widget.Toast
import kotlin.math.max

class MainActivity : Activity() {
    companion object { private const val PICK_MODEL = 4102
        private const val PICK_TEXTURE = 4104
        private const val PICK_EXPORT = 4105 }
    private data class SceneItem(val id: Int, val name: String, val primitive: Int)
    private val items = mutableListOf<SceneItem>()
    private lateinit var renderer: SceneRenderer
    private lateinit var viewport: OrbitSurface
    private lateinit var timelineLabel: TextView
    private lateinit var timelineSeekBar: SeekBar
    private lateinit var objectList: LinearLayout
    private lateinit var objectPanel: LinearLayout
    private var selectedActorId = 0
    private var selectedIndex = 0
    private var currentTransform = floatArrayOf(0f,.55f,0f,0f,0f,0f,1f,1f,1f)
    private var tool = "MOVE"
    private var frame = 0
    private var fps = 24
    private var quality = 2
    private var isPlaying = false
    private val handler = Handler(Looper.getMainLooper())
    private val playback = object : Runnable {
        override fun run() {
            if (!isPlaying) return
            frame = if (frame >= 240) 0 else frame + 1
            timelineSeekBar.progress = frame
            updateTimeline()
            viewport.requestRender()
            handler.postDelayed(this, (1000L / fps).coerceAtLeast(8L))
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.statusBarColor = Color.rgb(18,20,24)
        window.navigationBarColor = Color.rgb(18,20,24)
        NativeBridge.nativeSceneReset(fps, 240)
        selectedActorId = NativeBridge.nativeSceneAddObject(1)
        items.add(SceneItem(selectedActorId, "Actor 01", 0))
        renderer = SceneRenderer(1)
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.rgb(18,20,24))
        }
        root.addView(buildHeader())
        val workspace = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        objectPanel = buildObjectPanel()
        workspace.addView(objectPanel, LinearLayout.LayoutParams(dp(166), -1))
        val center = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.rgb(14,16,20))
        }
        center.addView(TextView(this).apply {
            text = "3D VIEWPORT   /   ${tool} TOOL"
            textSize = 10f
            letterSpacing = .08f
            setTextColor(Color.rgb(158,174,193))
            setPadding(dp(12),dp(8),dp(12),dp(8))
            setBackgroundColor(Color.rgb(23,26,32))
        })
        viewport = OrbitSurface(this).apply {
            setEGLContextClientVersion(2)
            setRenderer(renderer)
            renderMode = GLSurfaceView.RENDERMODE_WHEN_DIRTY
            setOnGesture { dx,dy ->
                when(tool) {
                    "ORBIT" -> renderer.orbit(dx,dy)
                    "PAN" -> renderer.pan(dx,dy)
                    "MOVE" -> transformSelected(0,dx*.012f,-dy*.012f)
                    "ROTATE" -> transformSelected(1,dy*.55f,dx*.55f)
                    "SCALE" -> transformSelected(2,dx*.012f,0f)
                }
                requestRender()
            }
        }
        center.addView(viewport, LinearLayout.LayoutParams(-1,0,1f))
        center.addView(buildTimeline())
        workspace.addView(center, LinearLayout.LayoutParams(0,-1,1f))
        workspace.addView(buildToolPanel(), LinearLayout.LayoutParams(dp(178),-1))
        root.addView(workspace, LinearLayout.LayoutParams(-1,0,1f))
        setContentView(root)
        refreshObjectList()
        updateTimeline()
    }

    private fun buildHeader() = LinearLayout(this).apply {
        orientation = LinearLayout.HORIZONTAL
        gravity = Gravity.CENTER_VERTICAL
        setPadding(dp(10),dp(4),dp(8),dp(4))
        setBackgroundColor(Color.rgb(27,30,36))
        addView(TextView(this@MainActivity).apply {
            text = "GSFM  /  GOLD SOURCE FILM MAKER"
            textSize = 14f
            setTextColor(Color.WHITE)
            typeface = android.graphics.Typeface.create("sans-serif-medium",0)
        },LinearLayout.LayoutParams(0,dp(44),1f))
        addView(actionButton("Import MDL") { pickModel() })
        addView(actionButton("Render") { exportMovie() })
        addView(actionButton("Settings") { showRenderSettings() })
        addView(actionButton("Save") {
            getSharedPreferences("gsfm_scene",MODE_PRIVATE).edit()
                .putInt("fps",fps).putInt("quality",quality).apply()
            Toast.makeText(this@MainActivity,"Editor settings saved",Toast.LENGTH_SHORT).show()
        })
    }

    private fun buildObjectPanel() = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(7),dp(7),dp(7),dp(7))
        setBackgroundColor(Color.rgb(25,28,34))
        addView(TextView(this@MainActivity).apply {
            text="SCENE / OBJECTS";textSize=10f;setTextColor(Color.rgb(164,180,199))
        })
        val scroll=ScrollView(this@MainActivity)
        objectList=LinearLayout(this@MainActivity).apply { orientation=LinearLayout.VERTICAL }
        scroll.addView(objectList)
        addView(scroll,LinearLayout.LayoutParams(-1,0,1f))
        addView(TextView(this@MainActivity).apply {
            text="ASSETS";textSize=10f;setTextColor(Color.rgb(164,180,199));setPadding(0,dp(8),0,dp(4))
        })
        addView(assetButton("＋ Cube"){addPrimitive("Cube",0)})
        addView(assetButton("□ Plane"){addPrimitive("Plane",1)})
        addView(assetButton("△ Triangle"){addPrimitive("Triangle",2)})
        addView(assetButton("◉ Sphere"){addPrimitive("Sphere",3)})
        addView(assetButton("✦ Point Light"){addPrimitive("Point Light",4)})
        addView(assetButton("Import GoldSrc"){pickModel()})
        addView(assetButton("Load _T.mdl"){pickTextureMdl()})
    }

    private fun buildToolPanel() = LinearLayout(this).apply {
        orientation=LinearLayout.VERTICAL
        setPadding(dp(7),dp(7),dp(7),dp(7))
        setBackgroundColor(Color.rgb(25,28,34))
        addView(TextView(this@MainActivity).apply{text="TOOLS";textSize=10f;setTextColor(Color.rgb(164,180,199))})
        listOf("MOVE","ROTATE","SCALE","ORBIT","PAN").forEach { mode ->
            addView(assetButton(if(mode==tool) "● $mode" else mode) {
                tool=mode
                viewport.invalidate()
                Toast.makeText(this@MainActivity,"$mode tool",Toast.LENGTH_SHORT).show()
            })
        }
        addView(TextView(this@MainActivity).apply{text="TRANSFORM";textSize=10f;setTextColor(Color.rgb(164,180,199));setPadding(0,dp(10),0,dp(4))})
        addView(assetButton("X  −   /   +"){adjustAxis(0)})
        addView(LinearLayout(this@MainActivity).apply {
            addView(assetButton("X−"){nudge(0,-.25f)})
            addView(assetButton("X+"){nudge(0,.25f)})
        })
        addView(LinearLayout(this@MainActivity).apply {
            addView(assetButton("Y−"){nudge(1,-.25f)})
            addView(assetButton("Y+"){nudge(1,.25f)})
        })
        addView(LinearLayout(this@MainActivity).apply {
            addView(assetButton("Z−"){nudge(2,-.25f)})
            addView(assetButton("Z+"){nudge(2,.25f)})
        })
        addView(assetButton("−  Rotate"){currentTransform[4]-=15f;applyTransform()})
        addView(assetButton("+  Rotate"){currentTransform[4]+=15f;applyTransform()})
        addView(assetButton("−  Scale"){scaleSelected(.85f)})
        addView(assetButton("+  Scale"){scaleSelected(1.15f)})
        addView(assetButton("◆ Keyframe"){addKeyframe()})
    }

    private fun buildTimeline() = LinearLayout(this).apply {
        orientation=LinearLayout.VERTICAL
        setPadding(dp(10),dp(4),dp(10),dp(5))
        setBackgroundColor(Color.rgb(27,30,36))
        val row=LinearLayout(this@MainActivity).apply{gravity=Gravity.CENTER_VERTICAL}
        timelineLabel=TextView(this@MainActivity).apply {
            text="TIMELINE";textSize=11f;setTextColor(Color.WHITE)
        }
        row.addView(timelineLabel,LinearLayout.LayoutParams(0,-2,1f))
        row.addView(actionButton("▶ / ❚❚"){togglePlayback()})
        row.addView(actionButton("◆ Key"){addKeyframe()})
        addView(row)
        timelineSeekBar=SeekBar(this@MainActivity).apply {
            max=240
            setOnSeekBarChangeListener(object:SeekBar.OnSeekBarChangeListener{
                override fun onProgressChanged(bar:SeekBar?,value:Int,fromUser:Boolean){if(fromUser){frame=value;updateTimeline();viewport.requestRender()}}
                override fun onStartTrackingTouch(bar:SeekBar?){}
                override fun onStopTrackingTouch(bar:SeekBar?){}
            })
        }
        addView(timelineSeekBar)
    }

    private fun addPrimitive(name:String,type:Int) {
        val id=NativeBridge.nativeSceneAddObject(if(type==4) 2 else 1)
        if(id<=0){Toast.makeText(this,"Scene object limit reached",Toast.LENGTH_SHORT).show();return}
        val index=items.size
        val transform=floatArrayOf((index%3-1)*1.2f,.55f,-(index/3)*1.2f,0f,0f,0f,1f,1f,1f)
        NativeBridge.nativeSceneSetTransform(id,transform)
        items.add(SceneItem(id,name,type))
        selectedActorId=id;selectedIndex=index;currentTransform=transform
        renderer.setActorCount(items.size)
        renderer.setActorPrimitive(index,type)
        renderer.setActorTransform(index,transform)
        refreshObjectList();updateTimeline();viewport.requestRender()
    }

    private fun refreshObjectList() {
        objectList.removeAllViews()
        items.forEachIndexed { index,item ->
            objectList.addView(assetButton((if(index==selectedIndex) "▸ " else "  ")+item.name) {
                selectedIndex=index;selectedActorId=item.id
                NativeBridge.nativeSceneGetTransform(item.id,frame.toFloat())?.let{currentTransform=it}
                refreshObjectList();updateTimeline();viewport.requestRender()
            })
        }
    }

    private fun transformSelected(kind:Int,a:Float,b:Float) {
        when(kind) {
            0->{currentTransform[0]+=a;currentTransform[1]+=b}
            1->{currentTransform[3]+=a;currentTransform[4]+=b}
            2->{val s=(1f+a).coerceIn(.1f,5f);for(i in 6..8)currentTransform[i]=(currentTransform[i]*s).coerceIn(.05f,20f)}
        }
        applyTransform()
    }
    private fun nudge(axis:Int,amount:Float){currentTransform[axis]+=amount;applyTransform()}
    private fun scaleSelected(factor:Float){for(i in 6..8)currentTransform[i]=(currentTransform[i]*factor).coerceIn(.05f,20f);applyTransform()}
    private fun adjustAxis(axis:Int){nudge(axis,.25f)}
    private fun applyTransform() {
        if(selectedActorId<=0)return
        NativeBridge.nativeSceneSetTransform(selectedActorId,currentTransform)
        renderer.setActorTransform(selectedIndex,currentTransform)
        updateTimelineLabel();viewport.requestRender()
    }
    private fun addKeyframe() {
        if(NativeBridge.nativeSceneAddKeyframe(selectedActorId,frame,currentTransform)){
            updateTimelineLabel();Toast.makeText(this,"Keyframe at $frame",Toast.LENGTH_SHORT).show()
        }
    }
    private fun updateTimeline() {
        if(selectedActorId>0)NativeBridge.nativeSceneGetTransform(selectedActorId,frame.toFloat())?.let{
            currentTransform=it;renderer.setActorTransform(selectedIndex,it)
        }
        updateTimelineLabel()
    }
    private fun updateTimelineLabel() {
        timelineLabel.text="TIMELINE   %02d:%02d   •   FRAME %d   •   %d FPS".format(frame/fps/60,frame/fps%60,frame,fps)
    }
    private fun togglePlayback() {
        isPlaying=!isPlaying
        if(isPlaying)handler.post(playback) else handler.removeCallbacks(playback)
    }

    private fun showRenderSettings() {
        val options=arrayOf("Low  ·  50% viewport","Medium  ·  100% viewport","High  ·  Full detail")
        AlertDialog.Builder(this).setTitle("Viewport quality").setSingleChoiceItems(options,quality){d,which->
            quality=which;NativeBridge.nativeViewportSetQuality(which);viewport.requestRender();d.dismiss()
            showFpsSettings()
        }.setNegativeButton("Close",null).show()
    }
    private fun showFpsSettings() {
        val rates=intArrayOf(24,30,60,120)
        AlertDialog.Builder(this).setTitle("Timeline / render FPS")
            .setSingleChoiceItems(arrayOf("24 FPS","30 FPS","60 FPS","120 FPS"),rates.indexOf(fps)){d,i->
                fps=rates[i]
                updateTimelineLabel();d.dismiss()
            }.setNegativeButton("Cancel",null).show()
    }

    private fun pickTextureMdl() {
        val intent=Intent(Intent.ACTION_OPEN_DOCUMENT).apply{addCategory(Intent.CATEGORY_OPENABLE);type="*/*"}
        startActivityForResult(intent,PICK_TEXTURE)
    }
    private fun pickModel() {
        val intent=Intent(Intent.ACTION_OPEN_DOCUMENT).apply{
            addCategory(Intent.CATEGORY_OPENABLE);type="*/*"
        }
        startActivityForResult(intent,PICK_MODEL)
    }
    @Deprecated("Document picker callback")
    override fun onActivityResult(requestCode:Int,resultCode:Int,data:Intent?) {
        super.onActivityResult(requestCode,resultCode,data)
        if(requestCode!=PICK_MODEL||resultCode!=RESULT_OK)return
        val uri:Uri=data?.data?:return
        try {
            val bytes=contentResolver.openInputStream(uri)?.use{input->
                val out=java.io.ByteArrayOutputStream();val buffer=ByteArray(8192);var total=0
                while(true){val n=input.read(buffer);if(n<0)break;total+=n
                    require(total<=64*1024*1024){"MDL exceeds 64 MiB"};out.write(buffer,0,n)}
                out.toByteArray()
            }?:error("Cannot read selected file")
            val report=NativeBridge.nativeImportMdl(bytes)
            if(report.startsWith("GoldSrc model imported")){
                renderer.setActorPrimitive(0,0)
                if(items.isNotEmpty())items[0]=items[0].copy(name=uri.lastPathSegment?.substringAfterLast('/')?:"GoldSrc Model")
                refreshObjectList();viewport.requestRender()
            }
            Toast.makeText(this,report,Toast.LENGTH_LONG).show()
        }catch(e:Exception){Toast.makeText(this,"Import failed: ${e.message}",Toast.LENGTH_LONG).show()}
    }

    private fun exportMovie() {
        Toast.makeText(this,"Movie export requires the encoder module; use the Render settings to choose FPS and quality.",Toast.LENGTH_LONG).show()
    }

    private fun actionButton(label:String,action:()->Unit)=Button(this).apply{
        text=label;textSize=10f;isAllCaps=false;setTextColor(Color.WHITE);setPadding(dp(5),0,dp(5),0)
        setOnClickListener{action()}
    }
    private fun assetButton(label:String,action:()->Unit)=Button(this).apply{
        text=label;textSize=10f;isAllCaps=false;setTextColor(Color.rgb(226,232,240))
        setBackgroundColor(Color.rgb(38,43,52));setPadding(dp(4),0,dp(4),0)
        layoutParams=LinearLayout.LayoutParams(-1,dp(38)).apply{bottomMargin=dp(3)}
        setOnClickListener{action()}
    }
    private fun dp(value:Int)= (value*resources.displayMetrics.density).toInt()

    override fun onDestroy(){isPlaying=false;handler.removeCallbacks(playback);super.onDestroy()}
    override fun onPause(){viewport.onPause();super.onPause()}
    override fun onResume(){super.onResume();if(::viewport.isInitialized)viewport.onResume()}
}

private class OrbitSurface(context: android.content.Context? = null) : GLSurfaceView(context ?: throw IllegalArgumentException("Context required")) {
    private var lastX=0f;private var lastY=0f
    private var callback:((Float,Float)->Unit)?=null
    fun setOnGesture(action:(Float,Float)->Unit){callback=action}
    override fun onTouchEvent(event:MotionEvent):Boolean{
        when(event.action){
            MotionEvent.ACTION_DOWN->{lastX=event.x;lastY=event.y;return true}
            MotionEvent.ACTION_MOVE->{val dx=event.x-lastX;val dy=event.y-lastY;lastX=event.x;lastY=event.y;callback?.invoke(dx,dy);return true}
        };return true
    }
}

private class SceneRenderer(initialActors:Int):GLSurfaceView.Renderer{
    init{NativeBridge.nativeViewportSetActors(initialActors)}
    fun setActorCount(count:Int)=NativeBridge.nativeViewportSetActors(count)
    fun setActorPrimitive(index:Int,type:Int)=NativeBridge.nativeViewportSetActorPrimitive(index,type)
    fun setActorTransform(index:Int,transform:FloatArray)=NativeBridge.nativeViewportSetActorTransform(index,transform)
    fun orbit(dx:Float,dy:Float)=NativeBridge.nativeViewportOrbit(dx,dy)
    fun pan(dx:Float,dy:Float)=NativeBridge.nativeViewportPanCamera(dx,dy)
    override fun onSurfaceCreated(gl:javax.microedition.khronos.opengles.GL10?,config:javax.microedition.khronos.egl.EGLConfig?){NativeBridge.nativeViewportCreate()}
    override fun onSurfaceChanged(gl:javax.microedition.khronos.opengles.GL10?,w:Int,h:Int){NativeBridge.nativeViewportResize(w,h)}
    override fun onDrawFrame(gl:javax.microedition.khronos.opengles.GL10?){NativeBridge.nativeViewportDraw()}
}

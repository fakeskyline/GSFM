package com.fakeskyline.gsfm

import android.app.Activity
import android.app.AlertDialog
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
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
import android.view.View
import android.widget.FrameLayout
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
        private const val PICK_EXPORT = 4105
        private const val PICK_SEQUENCE_GROUP = 4106 }
    private data class SceneItem(val id: Int, val name: String, val primitive: Int)
    private val items = mutableListOf<SceneItem>()
    private lateinit var renderer: SceneRenderer
    private lateinit var viewport: OrbitSurface
    private lateinit var gizmoOverlay: TransformGizmoView
    private lateinit var timelineLabel: TextView
    private lateinit var timelineSeekBar: SeekBar
    private lateinit var objectList: LinearLayout
    private lateinit var objectPanel: LinearLayout
    private var selectedActorId = 0
    private var selectedIndex = 0
    private var currentTransform = floatArrayOf(0f,.55f,0f,0f,0f,0f,1f,1f,1f)
    private var tool = "MOVE"
    private var cameraEnabled = false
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
        NativeBridge.nativeSceneSetTransform(selectedActorId, currentTransform)
        items.add(SceneItem(selectedActorId, "Actor 01", 0))
        renderer = SceneRenderer(1)
        renderer.setActorTransform(0, currentTransform)
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.rgb(18,20,24))
        }
        root.addView(buildHeader())
        val workspace = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        objectPanel = buildObjectPanel()
        workspace.addView(objectPanel, LinearLayout.LayoutParams(dp(138), -1))
        val center = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.rgb(14,16,20))
        }
        center.addView(TextView(this).apply {
            text = "SCENE VIEW   ·   ${tool}"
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
                    "ORBIT" -> { renderer.orbit(dx,dy); gizmoOverlay.invalidate() }
                    "PAN" -> { renderer.pan(dx,dy); gizmoOverlay.invalidate() }
                    "ROTATE" -> transformSelected(1,dy*.55f,dx*.55f)
                    "SCALE" -> transformSelected(2,dx*.012f,0f)
                }
                requestRender()
            }
        }
        val viewportLayer = FrameLayout(this)
        viewportLayer.addView(viewport, FrameLayout.LayoutParams(-1,-1))
        gizmoOverlay = TransformGizmoView(this) { axis, delta ->
            nudge(axis, delta * .012f)
        }
        viewportLayer.addView(gizmoOverlay, FrameLayout.LayoutParams(-1,-1))
        center.addView(viewportLayer, LinearLayout.LayoutParams(-1,0,1f))
        center.addView(buildTimeline())
        workspace.addView(center, LinearLayout.LayoutParams(0,-1,1f))
        workspace.addView(buildToolPanel(), LinearLayout.LayoutParams(dp(146),-1))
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
        addView(actionButton("Objects") { objectPanel.visibility=if(objectPanel.visibility==android.view.View.VISIBLE) android.view.View.GONE else android.view.View.VISIBLE })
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
        addView(assetButton("▱ Camera"){addCamera()})
        addView(assetButton("Import GoldSrc"){pickModel()})
        addView(assetButton("Load _T.mdl"){pickTextureMdl()})
        addView(assetButton("Load Seq Group 1"){pickSequenceGroup()})
        addView(assetButton("Sequences"){showSequences()})
        addView(assetButton("Skin Families"){showSkinFamilies()})
    }

    private fun buildToolPanel() = LinearLayout(this).apply {
        orientation=LinearLayout.VERTICAL
        setPadding(dp(7),dp(7),dp(7),dp(7))
        setBackgroundColor(Color.rgb(25,28,34))
        addView(TextView(this@MainActivity).apply{text="TOOLS";textSize=10f;setTextColor(Color.rgb(164,180,199))})
        listOf("MOVE","ROTATE","SCALE","ORBIT","PAN").forEach { mode ->
            addView(assetButton(if(mode==tool) "● $mode" else mode) {
                tool=mode
                gizmoOverlay.mode=mode
                gizmoOverlay.invalidate()
                viewport.invalidate()
                Toast.makeText(this@MainActivity,"$mode tool",Toast.LENGTH_SHORT).show()
            })
        }
        addView(assetButton(if(cameraEnabled) "● USE CAMERA" else "USE CAMERA") {
            cameraEnabled=!cameraEnabled
            updateSceneCamera()
            viewport.requestRender()
        })
        addView(TextView(this@MainActivity).apply{text="TRANSFORM";textSize=10f;setTextColor(Color.rgb(164,180,199));setPadding(0,dp(10),0,dp(4))})
        addView(LinearLayout(this@MainActivity).apply {
            addView(assetButton("X−"){nudge(0,-.25f)},LinearLayout.LayoutParams(0,dp(38),1f))
            addView(assetButton("X+"){nudge(0,.25f)},LinearLayout.LayoutParams(0,dp(38),1f))
        })
        addView(LinearLayout(this@MainActivity).apply {
            addView(assetButton("Y−"){nudge(1,-.25f)},LinearLayout.LayoutParams(0,dp(38),1f))
            addView(assetButton("Y+"){nudge(1,.25f)},LinearLayout.LayoutParams(0,dp(38),1f))
        })
        addView(LinearLayout(this@MainActivity).apply {
            addView(assetButton("Z−"){nudge(2,-.25f)},LinearLayout.LayoutParams(0,dp(38),1f))
            addView(assetButton("Z+"){nudge(2,.25f)},LinearLayout.LayoutParams(0,dp(38),1f))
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


    private fun addCamera() {
        val id=NativeBridge.nativeSceneAddObject(3)
        if(id<=0)return
        val index=items.size
        val transform=floatArrayOf(0f,2.5f,6f,0f,0f,0f,1f,1f,1f)
        NativeBridge.nativeSceneSetTransform(id,transform)
        items.add(SceneItem(id,"Camera ${index+1}",2))
        selectedActorId=id;selectedIndex=index;currentTransform=transform
        renderer.setActorCount(items.size);renderer.setActorPrimitive(index,2);renderer.setActorTransform(index,transform)
        cameraEnabled=true;updateSceneCamera();refreshObjectList();updateTimeline();viewport.requestRender()
    }

    private fun updateSceneCamera() {
        val yaw=Math.toRadians(currentTransform[4].toDouble())
        val pitch=Math.toRadians(currentTransform[3].toDouble())
        val dx=(kotlin.math.sin(yaw)*kotlin.math.cos(pitch)).toFloat()
        val dy=kotlin.math.sin(pitch).toFloat()
        val dz=(-kotlin.math.cos(yaw)*kotlin.math.cos(pitch)).toFloat()
        val camera=floatArrayOf(
            currentTransform[0],currentTransform[1],currentTransform[2],
            currentTransform[0]+dx,currentTransform[1]+dy,currentTransform[2]+dz,48f
        )
        NativeBridge.nativeViewportSetSceneCamera(camera,cameraEnabled)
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
        gizmoOverlay.setWorldPosition(currentTransform[0],currentTransform[1],currentTransform[2])
        updateTimelineLabel();gizmoOverlay.invalidate();viewport.requestRender()
    }
    private fun addKeyframe() {
        if(NativeBridge.nativeSceneAddKeyframe(selectedActorId,frame,currentTransform)){
            updateTimelineLabel();Toast.makeText(this,"Keyframe at $frame",Toast.LENGTH_SHORT).show()
        }
    }
    private fun updateTimeline() {
        NativeBridge.nativeSetModelFrame(frame)
        if(selectedActorId>0)NativeBridge.nativeSceneGetTransform(selectedActorId,frame.toFloat())?.let{
            currentTransform=it;renderer.setActorTransform(selectedIndex,it)
            if(items.getOrNull(selectedIndex)?.name?.startsWith("Camera")==true)updateSceneCamera()
        }
        gizmoOverlay.setWorldPosition(currentTransform[0],currentTransform[1],currentTransform[2])
        gizmoOverlay.invalidate()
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

    private fun showSequences() {
        val count=NativeBridge.nativeGetSequenceCount()
        if(count<=0){Toast.makeText(this,"Import a GoldSrc model first",Toast.LENGTH_SHORT).show();return}
        val labels=Array(count){i->"Sequence $i"}
        AlertDialog.Builder(this).setTitle("GoldSrc sequences").setItems(labels){_,which->
            NativeBridge.nativeSetSequence(which);frame=0;timelineSeekBar.progress=0;NativeBridge.nativeSetModelFrame(0);updateTimeline();viewport.requestRender()
        }.show()
    }
    private fun showSkinFamilies() {
        val count=NativeBridge.nativeGetSkinFamilyCount()
        if(count<=0){Toast.makeText(this,"No skin families in current model",Toast.LENGTH_SHORT).show();return}
        val labels=Array(count){i->"Skin family $i"}
        AlertDialog.Builder(this).setTitle("MDL skin families").setItems(labels){_,which->
            NativeBridge.nativeSetSkinFamily(which);viewport.requestRender()
        }.show()
    }
    private fun pickSequenceGroup() {
        val intent=Intent(Intent.ACTION_OPEN_DOCUMENT).apply{addCategory(Intent.CATEGORY_OPENABLE);type="*/*"}
        startActivityForResult(intent,PICK_SEQUENCE_GROUP)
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
        if(resultCode!=RESULT_OK)return
        val uri:Uri=data?.data?:return
        if(requestCode==PICK_EXPORT){renderMovie(uri);return}
        if(requestCode==PICK_SEQUENCE_GROUP){
            try {
                val bytes=contentResolver.openInputStream(uri)?.use{it.readBytes()}?:error("Cannot read sequence group")
                require(bytes.size<=64*1024*1024){"Sequence group exceeds 64 MiB"}
                Toast.makeText(this,NativeBridge.nativeLoadSequenceGroup(1,bytes),Toast.LENGTH_LONG).show()
                NativeBridge.nativeSetModelFrame(frame);viewport.requestRender()
            }catch(e:Exception){Toast.makeText(this,"Sequence group failed: ${e.message}",Toast.LENGTH_LONG).show()}
            return
        }
        if(requestCode==PICK_TEXTURE){
            try {
                val bytes=contentResolver.openInputStream(uri)?.use{it.readBytes()}?:error("Cannot read texture MDL")
                require(bytes.size<=64*1024*1024){"Texture MDL exceeds 64 MiB"}
                Toast.makeText(this,NativeBridge.nativeImportTextureMdl(bytes),Toast.LENGTH_LONG).show()
                viewport.requestRender()
            }catch(e:Exception){Toast.makeText(this,"Texture import failed: ${e.message}",Toast.LENGTH_LONG).show()}
            return
        }
        if(requestCode!=PICK_MODEL)return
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
                NativeBridge.nativeSetModelFrame(frame)
                if(items.isNotEmpty())items[0]=items[0].copy(name=uri.lastPathSegment?.substringAfterLast('/')?:"GoldSrc Model")
                refreshObjectList();viewport.requestRender()
            }
            Toast.makeText(this,report,Toast.LENGTH_LONG).show()
        }catch(e:Exception){Toast.makeText(this,"Import failed: ${e.message}",Toast.LENGTH_LONG).show()}
    }

    private fun exportMovie() {
        if(Build.VERSION.SDK_INT<24){Toast.makeText(this,"MP4 export requires Android 7.0+",Toast.LENGTH_LONG).show();return}
        val intent=Intent(Intent.ACTION_CREATE_DOCUMENT).apply{
            addCategory(Intent.CATEGORY_OPENABLE);type="video/mp4";putExtra(Intent.EXTRA_TITLE,"GSFM_Render.mp4")
        }
        startActivityForResult(intent,PICK_EXPORT)
    }

    private fun renderMovie(destination:Uri) {
        Toast.makeText(this,"Rendering H.264 MP4…",Toast.LENGTH_LONG).show()
        Thread {
            var codec:MediaCodec?=null
            var muxer:MediaMuxer?=null
            var muxerStarted=false
            val temp=File(cacheDir,"gsfm_render_${System.currentTimeMillis()}.mp4")
            try {
                val w=(viewport.width/2)*2;val h=(viewport.height/2)*2
                require(w>=2&&h>=2){"Viewport is too small"}
                val mime=MediaFormat.MIMETYPE_VIDEO_AVC
                val encoders=MediaCodecList(MediaCodecList.REGULAR_CODECS).codecInfos.filter { info ->
                    info.isEncoder&&info.supportedTypes.any{it.equals(mime,true)}
                }
                val semi=MediaCodecInfo.CodecCapabilities.COLOR_FormatYUV420SemiPlanar
                val planar=MediaCodecInfo.CodecCapabilities.COLOR_FormatYUV420Planar
                val encoder=encoders.firstOrNull { it.getCapabilitiesForType(mime).colorFormats.contains(semi) }
                    ?:encoders.firstOrNull { it.getCapabilitiesForType(mime).colorFormats.contains(planar) }
                    ?:error("No H.264 encoder with supported YUV420 input")
                val colorFormat=if(encoder.getCapabilitiesForType(mime).colorFormats.contains(semi))semi else planar
                codec=MediaCodec.createByCodecName(encoder.name)
                val format=MediaFormat.createVideoFormat(mime,w,h).apply{
                    setInteger(MediaFormat.KEY_COLOR_FORMAT,colorFormat)
                    setInteger(MediaFormat.KEY_BIT_RATE,(w*h*fps*.12f).toInt().coerceAtLeast(800_000))
                    setInteger(MediaFormat.KEY_FRAME_RATE,fps)
                    setInteger(MediaFormat.KEY_I_FRAME_INTERVAL,2)
                }
                codec.configure(format,null,null,MediaCodec.CONFIGURE_FLAG_ENCODE);codec.start()
                muxer=MediaMuxer(temp.absolutePath,MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4)
                val bufferInfo=MediaCodec.BufferInfo()
                var track=-1
                fun drain(end:Boolean) {
                    while(true) {
                        val index=codec!!.dequeueOutputBuffer(bufferInfo,if(end)10_000 else 0)
                        when {
                            index==MediaCodec.INFO_TRY_AGAIN_LATER->{if(!end)return}
                            index==MediaCodec.INFO_OUTPUT_FORMAT_CHANGED->{
                                check(!muxerStarted){"Encoder format changed twice"}
                                track=muxer!!.addTrack(codec!!.outputFormat);muxer!!.start();muxerStarted=true
                            }
                            index>=0->{
                                val output=codec!!.getOutputBuffer(index)
                                if(bufferInfo.size>0&&muxerStarted&&output!=null&&
                                    (bufferInfo.flags and MediaCodec.BUFFER_FLAG_CODEC_CONFIG)==0){
                                    output.position(bufferInfo.offset);output.limit(bufferInfo.offset+bufferInfo.size)
                                    muxer!!.writeSampleData(track,output,bufferInfo)
                                }
                                val eos=(bufferInfo.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM)!=0
                                codec!!.releaseOutputBuffer(index,false)
                                if(eos)return
                            }
                        }
                    }
                }
                val bitmap=Bitmap.createBitmap(w,h,Bitmap.Config.ARGB_8888)
                for(f in 0..240) {
                    val latch=CountDownLatch(1)
                    val copyResult=AtomicInteger(PixelCopy.ERROR_UNKNOWN)
                    runOnUiThread {
                        frame=f;timelineSeekBar.progress=frame;updateTimeline();viewport.requestRender()
                        handler.postDelayed({
                            PixelCopy.request(viewport,bitmap,{result->copyResult.set(result);latch.countDown()},handler)
                        },100L)
                    }
                    check(latch.await(5,TimeUnit.SECONDS)){"Frame capture timed out at $f"}
                    check(copyResult.get()==PixelCopy.SUCCESS){"Frame capture failed at $f"}
                    val yuv=if(colorFormat==planar)bitmapToI420(bitmap,w,h) else bitmapToNv12(bitmap,w,h)
                    val inputIndex=codec.dequeueInputBuffer(10_000)
                    check(inputIndex>=0){"Encoder input buffer timed out"}
                    val input=codec.getInputBuffer(inputIndex)?:error("Encoder input buffer missing")
                    input.clear();input.put(yuv)
                    codec.queueInputBuffer(inputIndex,0,yuv.size,f*1_000_000L/fps,0)
                    drain(false)
                }
                val eos=codec.dequeueInputBuffer(10_000)
                check(eos>=0){"Could not finish encoder stream"}
                codec.queueInputBuffer(eos,0,0,241*1_000_000L/fps,MediaCodec.BUFFER_FLAG_END_OF_STREAM)
                drain(true)
                bitmap.recycle()
                codec.stop();codec.release();codec=null
                if(muxerStarted)muxer!!.stop()
                muxer!!.release();muxer=null
                contentResolver.openOutputStream(destination,"w")?.use{out->temp.inputStream().use{it.copyTo(out)}}?:error("Cannot write MP4 file")
                runOnUiThread{frame=0;timelineSeekBar.progress=0;updateTimeline();viewport.requestRender();Toast.makeText(this,"MP4 render complete",Toast.LENGTH_LONG).show()}
            }catch(e:Exception){
                runOnUiThread{Toast.makeText(this,"Render failed: ${e.message}",Toast.LENGTH_LONG).show()}
            }finally{
                try{codec?.stop()}catch(_:Exception){}
                try{codec?.release()}catch(_:Exception){}
                try{if(muxerStarted)muxer?.stop()}catch(_:Exception){}
                try{muxer?.release()}catch(_:Exception){}
                temp.delete()
            }
        }.start()
    }

    private fun bitmapToI420(bitmap:Bitmap,w:Int,h:Int):ByteArray {
        val pixels=IntArray(w*h)
        bitmap.getPixels(pixels,0,w,0,0,w,h)
        val size=w*h
        val out=ByteArray(size*3/2)
        var yi=0
        for(y in 0 until h)for(x in 0 until w){
            val c=pixels[y*w+x]
            val r=(c shr 16)and 255
            val g=(c shr 8)and 255
            val b=c and 255
            out[yi++]=(((66*r+129*g+25*b+128) shr 8)+16).coerceIn(0,255).toByte()
        }
        var ui=size
        var vi=size+size/4
        for(y in 0 until h step 2)for(x in 0 until w step 2){
            var u=0
            var v=0
            for(dy in 0..1)for(dx in 0..1){
                val c=pixels[(y+dy)*w+x+dx]
                val r=(c shr 16)and 255
                val g=(c shr 8)and 255
                val b=c and 255
                u+=((-38*r-74*g+112*b+128) shr 8)+128
                v+=((112*r-94*g-18*b+128) shr 8)+128
            }
            out[ui++]=(u/4).coerceIn(0,255).toByte()
            out[vi++]=(v/4).coerceIn(0,255).toByte()
        }
        return out
    }

    private fun bitmapToNv12(bitmap:Bitmap,w:Int,h:Int):ByteArray {
        val pixels=IntArray(w*h);bitmap.getPixels(pixels,0,w,0,0,w,h)
        val out=ByteArray(w*h*3/2);var yi=0;var uv=w*h
        for(y in 0 until h)for(x in 0 until w){
            val c=pixels[y*w+x];val r=(c shr 16)and 255;val g=(c shr 8)and 255;val b=c and 255
            out[yi++]=(((66*r+129*g+25*b+128) shr 8)+16).coerceIn(0,255).toByte()
            if(y%2==0&&x%2==0){
                var u=0;var v=0
                for(dy in 0..1)for(dx in 0..1){
                    val q=pixels[(y+dy)*w+x+dx];val rr=(q shr 16)and 255;val gg=(q shr 8)and 255;val bb=q and 255
                    u+=((-38*rr-74*gg+112*bb+128) shr 8)+128
                    v+=((112*rr-94*gg-18*bb+128) shr 8)+128
                }
                out[uv++]=(u/4).coerceIn(0,255).toByte();out[uv++]=(v/4).coerceIn(0,255).toByte()
            }
        }
        return out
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


private class TransformGizmoView(
    context: android.content.Context,
    private val onAxisDrag: (Int, Float) -> Unit
) : View(context) {
    var mode: String = "MOVE"
    private val linePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 5f * resources.displayMetrics.density
        strokeCap = Paint.Cap.ROUND
    }
    private val fillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private var activeAxis = -1
    private var lastX = 0f
    private var lastY = 0f
    private var cx = 0f
    private var cy = 0f
    private var activeUnitX = 1f
    private var activeUnitY = 0f
    private var worldX = 0f
    private var worldY = 0f
    private var worldZ = 0f
    fun setWorldPosition(x:Float,y:Float,z:Float) {
        worldX=x;worldY=y;worldZ=z
        invalidate()
    }
    private fun project(x:Float,y:Float,z:Float):FloatArray? {
        val p=NativeBridge.nativeViewportProjectPoint(x,y,z)
        return if(p!=null&&p.size>=2&&p[0]>-999f) p else null
    }
    private fun updateProjectedCenter():Boolean {
        val p=project(worldX,worldY,worldZ)?:return false
        cx=p[0];cy=p[1]
        return cx>=-100f&&cy>=-100f&&cx<=width+100f&&cy<=height+100f
    }
    private fun axisEnd(axis:Int):FloatArray {
        val p=when(axis) {
            0 -> project(worldX+1f,worldY,worldZ)
            1 -> project(worldX,worldY+1f,worldZ)
            else -> project(worldX,worldY,worldZ+1f)
        }
        var dx=(p?.get(0)?:cx+1f)-cx
        var dy=(p?.get(1)?:cy)-cy
        val magnitude=kotlin.math.sqrt(dx*dx+dy*dy)
        if(magnitude<.01f){dx=if(axis==1)0f else 1f;dy=if(axis==1)-1f else 0f}
        else {dx/=magnitude;dy/=magnitude}
        val l=length
        return floatArrayOf(cx+dx*l,cy+dy*l,dx,dy)
    }
    private val length get() = 70f * resources.displayMetrics.density

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        if(mode!="MOVE"||!updateProjectedCenter())return
        val colors=intArrayOf(android.graphics.Color.rgb(239,83,80),android.graphics.Color.rgb(102,214,132),android.graphics.Color.rgb(86,156,255))
        val labels=arrayOf("X","Y","Z")
        for(axis in 0..2){
            val e=axisEnd(axis)
            drawAxis(canvas,e[0],e[1],colors[axis],labels[axis])
        }
        fillPaint.color=android.graphics.Color.WHITE
        canvas.drawCircle(cx,cy,5f*resources.displayMetrics.density,fillPaint)
    }

    private fun drawAxis(canvas:Canvas,x:Float,y:Float,color:Int,label:String) {
        linePaint.color=color
        fillPaint.color=color
        canvas.drawLine(cx,cy,x,y,linePaint)
        val angle=kotlin.math.atan2((y-cy).toDouble(),(x-cx).toDouble())
        val size=13f*resources.displayMetrics.density
        val path=Path().apply {
            moveTo(x,y)
            lineTo((x-size.toDouble()*kotlin.math.cos(angle-.48)).toFloat(),(y-size.toDouble()*kotlin.math.sin(angle-.48)).toFloat())
            lineTo((x-size.toDouble()*kotlin.math.cos(angle+.48)).toFloat(),(y-size.toDouble()*kotlin.math.sin(angle+.48)).toFloat())
            close()
        }
        canvas.drawPath(path,fillPaint)
        val text=Paint(Paint.ANTI_ALIAS_FLAG).apply {
            this.color=android.graphics.Color.WHITE
            textSize=12f*resources.displayMetrics.density
            typeface=android.graphics.Typeface.DEFAULT_BOLD
        }
        canvas.drawText(label,x+5f,y-5f,text)
    }

    override fun onTouchEvent(event:MotionEvent):Boolean {
        when(event.action) {
            MotionEvent.ACTION_DOWN -> {
                if(mode!="MOVE"||!updateProjectedCenter())return false
                activeAxis=-1
                for(axis in 0..2){
                    val e=axisEnd(axis)
                    val vx=e[0]-cx
                    val vy=e[1]-cy
                    val t=(((event.x-cx)*vx+(event.y-cy)*vy)/(vx*vx+vy*vy)).coerceIn(0f,1f)
                    val px=cx+t*vx
                    val py=cy+t*vy
                    if(kotlin.math.sqrt((event.x-px)*(event.x-px)+(event.y-py)*(event.y-py))<28f*resources.displayMetrics.density){
                        activeAxis=axis
                        activeUnitX=e[2]
                        activeUnitY=e[3]
                    }
                }
                if(activeAxis<0)return false
                lastX=event.x
                lastY=event.y
                parent?.requestDisallowInterceptTouchEvent(true)
                return true
            }
            MotionEvent.ACTION_MOVE -> {
                if(activeAxis<0)return false
                val dx=event.x-lastX
                val dy=event.y-lastY
                lastX=event.x
                lastY=event.y
                onAxisDrag(activeAxis,dx*activeUnitX+dy*activeUnitY)
                return true
            }
            MotionEvent.ACTION_UP,MotionEvent.ACTION_CANCEL -> {
                val handled=activeAxis>=0
                activeAxis=-1
                parent?.requestDisallowInterceptTouchEvent(false)
                return handled
            }
        }
        return activeAxis>=0
    }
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

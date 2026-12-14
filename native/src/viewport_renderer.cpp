#include <GLES2/gl2.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <vector>

namespace {
struct V { float p[3], n[3], uv[2]; };
struct Transform { float p[3]{0,0,0}, r[3]{0,0,0}, s[3]{1,1,1}; };
struct Vec3 { float x,y,z; };
using Mat4=float[16];
GLuint program=0, modelTexture=0;
GLint aPos=-1,aNormal=-1,aUv=-1,uMvp=-1,uModel=-1,uColor=-1,uSampler=-1,uTextured=-1,uLightPos=-1,uLightColor=-1,uLightPower=-1,uEmissive=-1;
int width=1,height=1,actorCount=1,quality=2;
float yaw=25,pitch=18,panX=0,panY=0;
Vec3 sceneLightPosition{2,4,2};
float sceneLightColor[3]{1.f,.82f,.58f};
float sceneLightPower=1.1f;
bool sceneCameraEnabled=false;
Vec3 sceneCameraPosition{0,2.5f,6};
Vec3 sceneCameraTarget{0,0,0};
float sceneCameraFov=48.f;
std::mutex stateMutex;
std::vector<Transform> transforms(1);
std::vector<int> primitiveTypes(1,0);
std::vector<V> modelVertices;
std::vector<uint8_t> modelRgba;
int modelWidth=0,modelHeight=0;
bool textureDirty=false;
std::vector<float> grid;

Vec3 sub(Vec3 a,Vec3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
Vec3 cross(Vec3 a,Vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
float dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
Vec3 norm(Vec3 v){float n=std::sqrt(std::max(0.000001f,dot(v,v)));return {v.x/n,v.y/n,v.z/n};}
void identity(Mat4 m){std::fill(m,m+16,0.f);m[0]=m[5]=m[10]=m[15]=1.f;}
void multiply(const Mat4 a,const Mat4 b,Mat4 o){Mat4 t{};for(int c=0;c<4;c++)for(int r=0;r<4;r++)for(int k=0;k<4;k++)t[c*4+r]+=a[k*4+r]*b[c*4+k];std::copy(t,t+16,o);}
void perspective(float f,float aspect,float n,float z,Mat4 o){std::fill(o,o+16,0.f);float q=1.f/std::tan(f*.5f);o[0]=q/aspect;o[5]=q;o[10]=(z+n)/(n-z);o[11]=-1;o[14]=2*z*n/(n-z);}
void lookAt(Vec3 eye,Vec3 center,Vec3 up,Mat4 o){Vec3 f=norm(sub(center,eye)),s=norm(cross(f,up)),u=cross(s,f);identity(o);o[0]=s.x;o[4]=s.y;o[8]=s.z;o[1]=u.x;o[5]=u.y;o[9]=u.z;o[2]=-f.x;o[6]=-f.y;o[10]=-f.z;o[12]=-dot(s,eye);o[13]=-dot(u,eye);o[14]=dot(f,eye);}
void modelMatrix(const Transform&t,Mat4 o){
 const float d=3.14159265358979323846f/180.f;
 float x=t.r[0]*d,y=t.r[1]*d,z=t.r[2]*d;
 Mat4 rx,ry,rz,tmp,rot;identity(rx);identity(ry);identity(rz);
 rx[5]=std::cos(x);rx[6]=std::sin(x);rx[9]=-std::sin(x);rx[10]=std::cos(x);
 ry[0]=std::cos(y);ry[2]=-std::sin(y);ry[8]=std::sin(y);ry[10]=std::cos(y);
 rz[0]=std::cos(z);rz[1]=std::sin(z);rz[4]=-std::sin(z);rz[5]=std::cos(z);
 multiply(rz,ry,tmp);multiply(tmp,rx,rot);identity(o);
 for(int c=0;c<3;c++)for(int r=0;r<3;r++)o[c*4+r]=rot[c*4+r]*t.s[c];
 o[12]=t.p[0];o[13]=t.p[1];o[14]=t.p[2];
}
GLuint shader(GLenum type,const char*src){GLuint s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(s);return 0;}return s;}
void ensureProgram(){
 if(program)return;
 const char*vs="attribute vec3 aPos;attribute vec3 aNormal;attribute vec2 aUv;uniform mat4 uMvp;uniform mat4 uModel;varying vec3 vN;varying vec2 vUv;varying vec3 vWorld;void main(){vN=mat3(uModel)*aNormal;vUv=aUv;vWorld=(uModel*vec4(aPos,1.0)).xyz;gl_Position=uMvp*vec4(aPos,1.0);}";
 const char*fs="precision mediump float;uniform vec4 uColor;uniform sampler2D uTex;uniform int uTextured;uniform int uEmissive;uniform vec3 uLightPos;uniform vec3 uLightColor;uniform float uLightPower;varying vec3 vN;varying vec2 vUv;varying vec3 vWorld;void main(){vec3 N=normalize(vN);vec3 L=normalize(uLightPos-vWorld);float diffuse=max(dot(N,L),0.0);float light=.22+diffuse*uLightPower;vec4 c=uColor;if(uTextured==1)c*=texture2D(uTex,vUv);vec3 result=uEmissive==1?c.rgb:c.rgb*(vec3(.28)+uLightColor*light);gl_FragColor=vec4(result,c.a);}";
 GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs);if(!v||!f)return;
 program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glBindAttribLocation(program,0,"aPos");glBindAttribLocation(program,1,"aNormal");glBindAttribLocation(program,2,"aUv");glLinkProgram(program);glDeleteShader(v);glDeleteShader(f);
 GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok){glDeleteProgram(program);program=0;return;}
 aPos=0;aNormal=1;aUv=2;uMvp=glGetUniformLocation(program,"uMvp");uModel=glGetUniformLocation(program,"uModel");uColor=glGetUniformLocation(program,"uColor");uSampler=glGetUniformLocation(program,"uTex");uTextured=glGetUniformLocation(program,"uTextured");uLightPos=glGetUniformLocation(program,"uLightPos");uLightColor=glGetUniformLocation(program,"uLightColor");uLightPower=glGetUniformLocation(program,"uLightPower");uEmissive=glGetUniformLocation(program,"uEmissive");
}
V vertex(float x,float y,float z,float nx,float ny,float nz,float u=0,float v=0){return {{x,y,z},{nx,ny,nz},{u,v}};}
void tri(std::vector<V>&o,V a,V b,V c){o.push_back(a);o.push_back(b);o.push_back(c);}
std::vector<V> makeCube(){
 std::vector<V> o;const float p[8][3]={{-.5f,-.5f,.5f},{.5f,-.5f,.5f},{.5f,.5f,.5f},{-.5f,.5f,.5f},{.5f,-.5f,-.5f},{-.5f,-.5f,-.5f},{-.5f,.5f,-.5f},{.5f,.5f,-.5f}};
 const int faces[6][4]={{0,1,2,3},{4,5,6,7},{5,0,3,6},{1,4,7,2},{3,2,7,6},{5,4,1,0}};
 const float n[6][3]={{0,0,1},{0,0,-1},{-1,0,0},{1,0,0},{0,1,0},{0,-1,0}};
 for(int f=0;f<6;f++){int*a=(int*)faces[f];V v0=vertex(p[a[0]][0],p[a[0]][1],p[a[0]][2],n[f][0],n[f][1],n[f][2],0,0),v1=vertex(p[a[1]][0],p[a[1]][1],p[a[1]][2],n[f][0],n[f][1],n[f][2],1,0),v2=vertex(p[a[2]][0],p[a[2]][1],p[a[2]][2],n[f][0],n[f][1],n[f][2],1,1),v3=vertex(p[a[3]][0],p[a[3]][1],p[a[3]][2],n[f][0],n[f][1],n[f][2],0,1);tri(o,v0,v1,v2);tri(o,v0,v2,v3);}return o;
}
std::vector<V> makePrimitive(int type){
 if(type==0)return makeCube();
 std::vector<V> o;
 if(type==1){V a=vertex(-.5f,0,-.5f,0,1,0,0,0),b=vertex(.5f,0,-.5f,0,1,0,1,0),c=vertex(.5f,0,.5f,0,1,0,1,1),d=vertex(-.5f,0,.5f,0,1,0,0,1);tri(o,a,c,b);tri(o,a,d,c);}
 else if(type==2){tri(o,vertex(0,.65f,0,0,0,1,.5f,1),vertex(-.55f,-.4f,0,0,0,1,0,0),vertex(.55f,-.4f,0,0,0,1,1,0));}
 else if(type==3||type==4){int rings=12,segs=18;for(int y=0;y<rings;y++){float v0=(float)y/rings,v1=(float)(y+1)/rings,phi0=v0*3.14159265f,phi1=v1*3.14159265f;for(int x=0;x<segs;x++){float u0=(float)x/segs,u1=(float)(x+1)/segs,t0=u0*6.2831853f,t1=u1*6.2831853f;auto point=[](float p,float t){float q=std::sin(p);return vertex(q*std::cos(t),std::cos(p),q*std::sin(t),q*std::cos(t),std::cos(p),q*std::sin(t),t/6.2831853f,p/3.14159265f);};V a=point(phi0,t0),b=point(phi1,t0),c=point(phi1,t1),d=point(phi0,t1);tri(o,a,b,c);tri(o,a,c,d);}}}
 return o;
}
void draw(const std::vector<V>&v,const Mat4&vp,const Transform&t,float r,float g,float b,bool textured=false,bool emissive=false){
 if(v.empty())return;Mat4 m,mvp;modelMatrix(t,m);multiply(vp,m,mvp);glUniformMatrix4fv(uMvp,1,GL_FALSE,mvp);glUniformMatrix4fv(uModel,1,GL_FALSE,m);glUniform4f(uColor,r,g,b,1);glUniform1i(uTextured,textured?1:0);glUniform1i(uEmissive,emissive?1:0);glUniform3f(uLightPos,sceneLightPosition.x,sceneLightPosition.y,sceneLightPosition.z);glUniform3f(uLightColor,sceneLightColor[0],sceneLightColor[1],sceneLightColor[2]);glUniform1f(uLightPower,sceneLightPower);
 glEnableVertexAttribArray(aPos);glEnableVertexAttribArray(aNormal);glEnableVertexAttribArray(aUv);
 glVertexAttribPointer(aPos,3,GL_FLOAT,GL_FALSE,sizeof(V),&v[0].p[0]);glVertexAttribPointer(aNormal,3,GL_FLOAT,GL_FALSE,sizeof(V),&v[0].n[0]);glVertexAttribPointer(aUv,2,GL_FLOAT,GL_FALSE,sizeof(V),&v[0].uv[0]);glDrawArrays(GL_TRIANGLES,0,(GLsizei)v.size());
 glDisableVertexAttribArray(aPos);glDisableVertexAttribArray(aNormal);glDisableVertexAttribArray(aUv);
}
void uploadTexture(){
 std::vector<uint8_t> pixels;
 int w=0,h=0;
 {
  std::lock_guard<std::mutex> lock(stateMutex);
  if(!textureDirty)return;
  pixels=modelRgba;w=modelWidth;h=modelHeight;textureDirty=false;
 }
 if(modelTexture)glDeleteTextures(1,&modelTexture);
 modelTexture=0;
 if(w>0&&h>0&&!pixels.empty()){
  glGenTextures(1,&modelTexture);
  glBindTexture(GL_TEXTURE_2D,modelTexture);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  glPixelStorei(GL_UNPACK_ALIGNMENT,1);
  glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
 }
}
}
extern "C" void GSFM_ViewportCreate(){ensureProgram();glEnable(GL_DEPTH_TEST);glClearColor(.075f,.085f,.105f,1);grid.clear();for(int i=-20;i<=20;i++){float p=i*.5f;grid.insert(grid.end(),{p,0,-10,p,0,10,-10,0,p,10,0,p});}}
extern "C" void GSFM_ViewportResize(int w,int h){width=std::max(1,w);height=std::max(1,h);int divisor=quality==0?2:(quality==1?1:1);glViewport(0,0,std::max(1,width/divisor),std::max(1,height/divisor));}
extern "C" void GSFM_ViewportOrbit(float dx,float dy){std::lock_guard<std::mutex>l(stateMutex);yaw+=dx*.45f;pitch=std::clamp(pitch+dy*.35f,-80.f,80.f);}
extern "C" void GSFM_ViewportPanCamera(float dx,float dy){std::lock_guard<std::mutex>l(stateMutex);panX+=dx*.008f;panY-=dy*.008f;}
extern "C" void GSFM_ViewportSetQuality(int q){std::lock_guard<std::mutex>l(stateMutex);quality=std::clamp(q,0,2);}
extern "C" void GSFM_ViewportSetSceneCamera(const float* values,int enabled){if(!values)return;std::lock_guard<std::mutex>l(stateMutex);sceneCameraEnabled=enabled!=0;sceneCameraPosition={values[0],values[1],values[2]};sceneCameraTarget={values[3],values[4],values[5]};sceneCameraFov=std::clamp(values[6],20.f,100.f);}
extern "C" void GSFM_ViewportSetLight(float x,float y,float z,float r,float g,float b,float power){std::lock_guard<std::mutex>l(stateMutex);sceneLightPosition={x,y,z};sceneLightColor[0]=r;sceneLightColor[1]=g;sceneLightColor[2]=b;sceneLightPower=std::clamp(power,0.f,8.f);}
extern "C" void GSFM_ViewportSetActors(int count){std::lock_guard<std::mutex>l(stateMutex);actorCount=std::clamp(count,1,128);transforms.resize((size_t)actorCount);primitiveTypes.resize((size_t)actorCount,0);for(int i=0;i<actorCount;i++)if(i>0&&transforms[(size_t)i].p[0]==0&&transforms[(size_t)i].p[2]==0){transforms[(size_t)i].p[0]=(i%4-1.5f)*1.35f;transforms[(size_t)i].p[1]=.55f;transforms[(size_t)i].p[2]=-(i/4)*1.45f;}}
extern "C" void GSFM_ViewportSetActorPosition(int i,float x,float y,float z){std::lock_guard<std::mutex>l(stateMutex);if(i<0||i>=actorCount)return;transforms[(size_t)i].p[0]=x;transforms[(size_t)i].p[1]=y;transforms[(size_t)i].p[2]=z;}
extern "C" void GSFM_ViewportSetActorTransform(int i,const float*t){if(!t)return;std::lock_guard<std::mutex>l(stateMutex);if(i<0||i>=actorCount)return;auto&v=transforms[(size_t)i];for(int k=0;k<3;k++){v.p[k]=t[k];v.r[k]=t[k+3];v.s[k]=std::clamp(t[k+6],.02f,100.f);}}
extern "C" void GSFM_ViewportSetActorPrimitive(int i,int type){std::lock_guard<std::mutex>l(stateMutex);if(i>=0&&i<actorCount)primitiveTypes[(size_t)i]=std::clamp(type,0,4);}
extern "C" void GSFM_ViewportSetTexture(const uint8_t*rgba,int w,int h){
 std::lock_guard<std::mutex>l(stateMutex);modelWidth=w;modelHeight=h;modelRgba.clear();
 if(rgba&&w>0&&h>0&&(size_t)w*(size_t)h<=16777216u)modelRgba.assign(rgba,rgba+(size_t)w*(size_t)h*4u);
 textureDirty=true;
}
extern "C" void GSFM_ViewportSetGeometry(const float*data,int count){
 std::lock_guard<std::mutex>l(stateMutex);modelVertices.clear();
 if(data&&count>0){modelVertices.resize((size_t)count);for(int i=0;i<count;i++){const float*p=data+(size_t)i*8;modelVertices[(size_t)i]=vertex(p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7]);}}
}
extern "C" void GSFM_ViewportSetModel(const float*data,int count,const uint8_t*rgba,int w,int h){
 std::lock_guard<std::mutex>l(stateMutex);modelVertices.clear();
 if(data&&count>0){modelVertices.resize((size_t)count);for(int i=0;i<count;i++){const float*p=data+(size_t)i*8;modelVertices[(size_t)i]=vertex(p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7]);}}
 modelWidth=w;modelHeight=h;modelRgba.clear();
 if(rgba&&w>0&&h>0&&(size_t)w*(size_t)h<=16777216u)modelRgba.assign(rgba,rgba+(size_t)w*(size_t)h*4u);
 textureDirty=true;
}

extern "C" void GSFM_ViewportProjectPoint(float x,float y,float z,float* out){
 if(!out)return;
 float cy,cp,px,py;bool useCamera;Vec3 cameraPosition,cameraTarget;float fov;int w,h;
 {
  std::lock_guard<std::mutex> lock(stateMutex);
  cy=yaw;cp=pitch;px=panX;py=panY;useCamera=sceneCameraEnabled;
  cameraPosition=sceneCameraPosition;cameraTarget=sceneCameraTarget;fov=sceneCameraFov;w=width;h=height;
 }
 const float pi=3.14159265f,yr=cy*pi/180.f,pr=cp*pi/180.f,radius=5.5f;
 Vec3 target=useCamera?cameraTarget:Vec3{px,py,0};
 Vec3 eye=useCamera?cameraPosition:Vec3{radius*std::cos(pr)*std::sin(yr)+px,radius*std::sin(pr)+1+py,radius*std::cos(pr)*std::cos(yr)};
 Mat4 proj,view,vp;perspective((useCamera?fov:48.f)*pi/180.f,(float)w/(float)h,.05f,500.f,proj);lookAt(eye,target,{0,1,0},view);multiply(proj,view,vp);
 const float cx=vp[0]*x+vp[4]*y+vp[8]*z+vp[12];
 const float cyv=vp[1]*x+vp[5]*y+vp[9]*z+vp[13];
 const float cw=vp[3]*x+vp[7]*y+vp[11]*z+vp[15];
 if(cw<=.001f){out[0]=-1000.f;out[1]=-1000.f;return;}
 out[0]=(cx/cw*.5f+.5f)*(float)w;
 out[1]=(1.f-(cyv/cw*.5f+.5f))*(float)h;
}

extern "C" void GSFM_ViewportDraw(){
 ensureProgram();if(!program)return;glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 float cy,cp,px,py;int count,q;bool useSceneCamera;Vec3 cameraPosition,cameraTarget;float cameraFov;std::vector<Transform> ts;std::vector<int> types;std::vector<V> imported;
 {std::lock_guard<std::mutex>l(stateMutex);cy=yaw;cp=pitch;px=panX;py=panY;count=actorCount;q=quality;useSceneCamera=sceneCameraEnabled;cameraPosition=sceneCameraPosition;cameraTarget=sceneCameraTarget;cameraFov=sceneCameraFov;ts=transforms;types=primitiveTypes;imported=modelVertices;}
 const float renderScale=q==0?.5f:(q==1?.75f:1.f);const int rw=std::max(1,(int)(width*renderScale)),rh=std::max(1,(int)(height*renderScale));glViewport((width-rw)/2,(height-rh)/2,rw,rh);
 uploadTexture();const float pi=3.14159265f,yr=cy*pi/180,pr=cp*pi/180,radius=5.5f;
 Vec3 target=useSceneCamera?cameraTarget:Vec3{px,py,0};
 Vec3 eye=useSceneCamera?cameraPosition:Vec3{radius*std::cos(pr)*std::sin(yr)+px,radius*std::sin(pr)+1+py,radius*std::cos(pr)*std::cos(yr)};
 Mat4 proj,view,vp;perspective((useSceneCamera?cameraFov:48.f)*pi/180,(float)width/(float)height,.05f,500,proj);lookAt(eye,target,{0,1,0},view);multiply(proj,view,vp);glUseProgram(program);
 glUniform1i(uTextured,0);
 // Grid as thin line segments, deliberately independent of object transforms.
 static const std::vector<V> unused;
 glDisable(GL_CULL_FACE);
 for(int i=-20;i<=20;i++){float p=i*.5f;Transform t;std::vector<V> line={vertex(p,0,-10,0,1,0),vertex(p,0,10,0,1,0),vertex(-10,0,p,0,1,0),vertex(10,0,p,0,1,0)};Mat4 m,mvp;identity(m);multiply(vp,m,mvp);glUniformMatrix4fv(uMvp,1,GL_FALSE,mvp);glUniform4f(uColor,.25f,.29f,.35f,1);glEnableVertexAttribArray(aPos);glVertexAttribPointer(aPos,3,GL_FLOAT,GL_FALSE,sizeof(V),&line[0].p[0]);glDisableVertexAttribArray(aNormal);glDisableVertexAttribArray(aUv);glDrawArrays(GL_LINES,0,4);glDisableVertexAttribArray(aPos);}
 for(int i=0;i<count&&i<(int)ts.size();i++){if(i==0&&!imported.empty()){if(modelTexture){glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,modelTexture);glUniform1i(uSampler,0);}draw(imported,vp,ts[(size_t)i],1,1,1,modelTexture!=0);}else{auto shape=makePrimitive(types[(size_t)i]);float r=i==0?.30f:.55f,g=i==0?.72f:.60f,b=i==0?1.f:.72f;if(types[(size_t)i]==4){r=1.f;g=.72f;b=.20f;}draw(shape,vp,ts[(size_t)i],r,g,b,false,types[(size_t)i]==4);}}
}

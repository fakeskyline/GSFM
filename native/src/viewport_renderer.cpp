#include <GLES2/gl2.h>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <vector>

namespace {
GLuint gProgram = 0;
GLint gPosition = -1;
GLint gMvp = -1;
GLint gColor = -1;
int gWidth = 1;
int gHeight = 1;
int gActors = 1;
float gYaw = 25.0f;
float gPitch = 18.0f;
std::mutex gStateMutex;
struct Vec3 { float x, y, z; };
using Mat4 = float[16];
std::vector<float> gGrid;
std::vector<float> gCube;
std::vector<Vec3> gActorPositions;

Vec3 Sub(Vec3 a, Vec3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
Vec3 Cross(Vec3 a, Vec3 b) { return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
float Dot(Vec3 a, Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Vec3 Normalize(Vec3 v) {
    const float n = std::sqrt(std::max(0.000001f, Dot(v,v)));
    return {v.x/n,v.y/n,v.z/n};
}
void Identity(Mat4 out) {
    std::fill(out, out+16, 0.0f);
    out[0]=out[5]=out[10]=out[15]=1.0f;
}
void Multiply(const Mat4 a, const Mat4 b, Mat4 out) {
    Mat4 result{};
    for (int c=0;c<4;c++) for (int r=0;r<4;r++)
        for (int k=0;k<4;k++) result[c*4+r] += a[k*4+r]*b[c*4+k];
    std::copy(result,result+16,out);
}
void Perspective(float fov, float aspect, float nearZ, float farZ, Mat4 out) {
    std::fill(out,out+16,0.0f);
    const float f=1.0f/std::tan(fov*0.5f);
    out[0]=f/aspect; out[5]=f;
    out[10]=(farZ+nearZ)/(nearZ-farZ);
    out[11]=-1.0f;
    out[14]=(2.0f*farZ*nearZ)/(nearZ-farZ);
}
void LookAt(Vec3 eye, Vec3 center, Vec3 up, Mat4 out) {
    const Vec3 f=Normalize(Sub(center,eye));
    const Vec3 s=Normalize(Cross(f,up));
    const Vec3 u=Cross(s,f);
    Identity(out);
    out[0]=s.x; out[4]=s.y; out[8]=s.z;
    out[1]=u.x; out[5]=u.y; out[9]=u.z;
    out[2]=-f.x; out[6]=-f.y; out[10]=-f.z;
    out[12]=-Dot(s,eye); out[13]=-Dot(u,eye); out[14]=Dot(f,eye);
}
GLuint Compile(GLenum type, const char* source) {
    GLuint shader=glCreateShader(type);
    glShaderSource(shader,1,&source,nullptr);
    glCompileShader(shader);
    GLint ok=GL_FALSE;
    glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if (!ok) { glDeleteShader(shader); return 0; }
    return shader;
}
void AddLine(std::vector<float>& out,float ax,float ay,float az,float bx,float by,float bz) {
    out.insert(out.end(),{ax,ay,az,bx,by,bz});
}
void BuildGeometry() {
    gGrid.clear();
    for(int i=-10;i<=10;i++) {
        const float p=static_cast<float>(i)*0.5f;
        AddLine(gGrid,p,0,-5,p,0,5);
        AddLine(gGrid,-5,0,p,5,0,p);
    }
    const float p[8][3]={
        {-.5f,-.5f,.5f},{.5f,-.5f,.5f},{.5f,.5f,.5f},{-.5f,.5f,.5f},
        {.5f,-.5f,-.5f},{-.5f,-.5f,-.5f},{-.5f,.5f,-.5f},{.5f,.5f,-.5f}
    };
    const int indices[]={0,1,2,0,2,3,4,5,6,4,6,7,5,0,3,5,3,6,
                         1,4,7,1,7,2,3,2,7,3,7,6,5,4,1,5,1,0};
    gCube.clear();
    for(int index:indices) for(float axis:p[index]) gCube.push_back(axis);
}
void Draw(const std::vector<float>& vertices, GLenum mode, const Mat4& vp,
          float x,float y,float z,float r,float g,float b) {
    Mat4 model; Identity(model);
    model[12]=x; model[13]=y; model[14]=z;
    Mat4 mvp; Multiply(vp,model,mvp);
    glUniformMatrix4fv(gMvp,1,GL_FALSE,mvp);
    glUniform4f(gColor,r,g,b,1.0f);
    glEnableVertexAttribArray(static_cast<GLuint>(gPosition));
    glVertexAttribPointer(static_cast<GLuint>(gPosition),3,GL_FLOAT,GL_FALSE,0,vertices.data());
    glDrawArrays(mode,0,static_cast<GLsizei>(vertices.size()/3));
    glDisableVertexAttribArray(static_cast<GLuint>(gPosition));
}
} // namespace

extern "C" void GSFM_ViewportCreate() {
    const char* vertex="attribute vec3 aPosition; uniform mat4 uMvp; void main(){gl_Position=uMvp*vec4(aPosition,1.0);}";
    const char* fragment="precision mediump float; uniform vec4 uColor; void main(){gl_FragColor=uColor;}";
    const GLuint vs=Compile(GL_VERTEX_SHADER,vertex);
    const GLuint fs=Compile(GL_FRAGMENT_SHADER,fragment);
    if(!vs || !fs) return;
    gProgram=glCreateProgram();
    glAttachShader(gProgram,vs); glAttachShader(gProgram,fs); glLinkProgram(gProgram);
    glDeleteShader(vs); glDeleteShader(fs);
    GLint linked=GL_FALSE; glGetProgramiv(gProgram,GL_LINK_STATUS,&linked);
    if(!linked){glDeleteProgram(gProgram);gProgram=0;return;}
    gPosition=glGetAttribLocation(gProgram,"aPosition");
    gMvp=glGetUniformLocation(gProgram,"uMvp");
    gColor=glGetUniformLocation(gProgram,"uColor");
    BuildGeometry();
    glEnable(GL_DEPTH_TEST);
    glClearColor(.075f,.085f,.105f,1.0f);
}
extern "C" void GSFM_ViewportResize(int width,int height) {
    gWidth=std::max(1,width); gHeight=std::max(1,height);
    glViewport(0,0,gWidth,gHeight);
}
extern "C" void GSFM_ViewportOrbit(float dx,float dy) {
    std::lock_guard<std::mutex> lock(gStateMutex);
    gYaw+=dx*.45f;
    gPitch=std::clamp(gPitch+dy*.35f,-65.0f,65.0f);
}
extern "C" void GSFM_ViewportSetActors(int count) {
    std::lock_guard<std::mutex> lock(gStateMutex);
    gActors=std::clamp(count,1,128);
    const std::size_t oldSize = gActorPositions.size();
    gActorPositions.resize(static_cast<std::size_t>(gActors));
    for (std::size_t i=oldSize; i<gActorPositions.size(); ++i) {
        gActorPositions[i] = {
            (static_cast<float>(i%4)-1.5f)*1.35f,
            .55f,
            -static_cast<float>(i/4)*1.45f
        };
    }
}
extern "C" void GSFM_ViewportSetActorPosition(int index, float x, float y, float z) {
    std::lock_guard<std::mutex> lock(gStateMutex);
    if (index < 0 || index >= gActors) return;
    const std::size_t at = static_cast<std::size_t>(index);
    if (at >= gActorPositions.size()) gActorPositions.resize(at+1u);
    gActorPositions[at] = {x,y,z};
}
extern "C" void GSFM_ViewportDraw() {
    if(!gProgram) return;
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    float yaw,pitch; int actors; std::vector<Vec3> actorPositions;
    { std::lock_guard<std::mutex> lock(gStateMutex); yaw=gYaw; pitch=gPitch; actors=gActors; actorPositions=gActorPositions; }
    constexpr float pi=3.14159265358979323846f;
    const float yr=yaw*pi/180.0f, pr=pitch*pi/180.0f, radius=8.5f;
    const Vec3 eye={radius*std::cos(pr)*std::sin(yr),radius*std::sin(pr)+1.0f,radius*std::cos(pr)*std::cos(yr)};
    Mat4 projection,view,vp;
    Perspective(48.0f*pi/180.0f,static_cast<float>(gWidth)/static_cast<float>(gHeight),.1f,100.0f,projection);
    LookAt(eye,{0,0,0},{0,1,0},view);
    Multiply(projection,view,vp);
    glUseProgram(gProgram);
    Draw(gGrid,GL_LINES,vp,0,0,0,.30f,.35f,.42f);
    static const std::vector<float> xAxis={-5,.012f,0,5,.012f,0};
    static const std::vector<float> zAxis={0,.012f,-5,0,.012f,5};
    Draw(xAxis,GL_LINES,vp,0,0,0,.82f,.28f,.28f);
    Draw(zAxis,GL_LINES,vp,0,0,0,.28f,.72f,.40f);
    for(int i=0;i<actors;i++){
        const Vec3 position = static_cast<std::size_t>(i) < actorPositions.size()
            ? actorPositions[static_cast<std::size_t>(i)] : Vec3{0,.55f,0};
        const bool selected=(i==0);
        Draw(gCube,GL_TRIANGLES,vp,position.x,position.y,position.z,
             selected?.28f:.48f,selected?.68f:.55f,selected?.98f:.67f);
    }
}

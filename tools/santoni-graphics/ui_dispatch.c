/* GLI calls use the exact retained20H392 slot/signature metadata. Resource
 * import is CPU staging; this code never exposes IOSurface memory for DMA. */
#include "ui_dispatch.h"
#include "ui_backend.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern unsigned ugg_ca_current_function(void);
extern bool ugg_ca_get_uniforms(unsigned fn_id, float out[20], uint8_t *count);
bool sgfx_ui_bind(void *context)
{return context && sgfx_ui_context_bind(context);}
void sgfx_ui_unsupported(void *context,unsigned slot)
{sgfx_ui_context_fail(context,SGFX_UI_UNSUPPORTED,slot);}
void sgfx_ui_trace_slot(unsigned slot,const char *name)
{
    static uint64_t seen[17];
    static unsigned printed;
    if(slot>=1036u || printed>=120u)return;
    uint64_t mask=1ull<<(slot&63u);
    if(seen[slot>>6]&mask)return;
    seen[slot>>6]|=mask;
    printed++;
    fprintf(stderr,"UGG GL[%u]: slot=%u %s\n",printed,slot,name);
    (void)fflush(stderr);
}
_Noreturn void sgfx_ui_invalid(void *context)
{sgfx_ui_unsupported(context,UINT32_MAX);abort();}
void sgfx_ui_noop(void *context) {(void)context;}
static bool handle(void *context,GLhandleARB value,GLuint *out)
{
    if(!sgfx_ui_bind(context))return false;
    uintptr_t v=(uintptr_t)value;
    if(v>UINT32_MAX) {sgfx_ui_unsupported(context,UINT32_MAX);return false;}
    *out=(GLuint)v;return true;
}
static int unit(void *context)
{
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);
    if(m && m->active_unit_tracked)return (int)m->active_unit;
    GLint active=0;glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
    if(active<(GLint)GL_TEXTURE0 || (unsigned)(active-GL_TEXTURE0)>=SGFX_UI_UNITS) {
        sgfx_ui_unsupported(context,342);return -1;
    }
    int u=active-(GLint)GL_TEXTURE0;
    if(m) {m->active_unit=(uint32_t)u;m->active_unit_tracked=true;}
    return u;
}
void sgfx_ui_ActiveTexture(void *context,GLenum texture)
{
    sgfx_ui_trace_slot(342,"glActiveTexture");
    if(!sgfx_ui_bind(context))return;
    glActiveTexture(texture);
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);
    if(m && texture>=GL_TEXTURE0 && (unsigned)(texture-GL_TEXTURE0)<SGFX_UI_UNITS) {
        m->active_unit=(uint32_t)(texture-GL_TEXTURE0);
        m->active_unit_tracked=true;
    }
}
void sgfx_ui_UseProgramObjectARB(void *context,GLhandleARB object)
{
    sgfx_ui_trace_slot(600,"glUseProgramObjectARB");
    GLuint name;if(!handle(context,object,&name))return;
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);
    if(m)m->current_program=name;
    glUseProgram(name);
}
void sgfx_ui_UniformMatrix4fv(void *context,GLint location,GLsizei count,GLboolean transpose,const GLfloat *value)
{
    sgfx_ui_trace_slot(620,"glUniformMatrix4fv");
    if(!sgfx_ui_bind(context))return;
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);
    if(m && value && count>=1 && !transpose) {
        memcpy(m->last_matrix,value,sizeof(m->last_matrix));
        m->has_last_matrix=true;
    }
    if(m && m->current_program==0u)return;
    glUniformMatrix4fv(location,count,transpose,value);
}
GLenum sgfx_ui_target(void *context,GLenum target)
{
    if(target!=GL_TEXTURE_2D && target!=GL_TEXTURE_RECTANGLE)return target;
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);int u=unit(context);
    if(!m || u<0)return GL_TEXTURE_2D;
    glBindTexture(GL_TEXTURE_2D,target==GL_TEXTURE_RECTANGLE?m->texture_rect[u]:m->texture_2d[u]);
    return GL_TEXTURE_2D;
}
void sgfx_ui_DeleteObjectARB(void *context,GLhandleARB object)
{
    GLuint name;if(!handle(context,object,&name))return;
    if(glIsProgram(name))glDeleteProgram(name);else glDeleteShader(name);
}
void sgfx_ui_GetObjectParameterivARB(void *context,GLhandleARB object,GLenum pname,GLint *out)
{
    GLuint name;if(!out || !handle(context,object,&name))return;
    bool program=glIsProgram(name);
    if(pname==GL_OBJECT_TYPE_ARB)*out=program?GL_PROGRAM_OBJECT_ARB:GL_SHADER_OBJECT_ARB;
    else if(program)glGetProgramiv(name,pname,out);
    else glGetShaderiv(name,pname==GL_OBJECT_SUBTYPE_ARB?GL_SHADER_TYPE:pname,out);
}
void sgfx_ui_GetInfoLogARB(void *context,GLhandleARB object,GLsizei size,GLsizei *length,GLcharARB *out)
{
    GLuint name;if(!handle(context,object,&name))return;
    if(glIsProgram(name))glGetProgramInfoLog(name,size,length,out);else glGetShaderInfoLog(name,size,length,out);
}
void sgfx_ui_GetAttachedObjectsARB(void *context,GLhandleARB object,GLsizei max,GLsizei *count,GLhandleARB *out)
{
    GLuint name;if(!handle(context,object,&name))return;
    if(max<0 || (max && !out) || (unsigned)max>64) {sgfx_ui_unsupported(context,631);return;}
    GLuint names[64];GLsizei n=0;glGetAttachedShaders(name,max,&n,names);
    if(n<0 || n>max) {sgfx_ui_unsupported(context,631);return;}
    for(GLsizei i=0;i<n;i++)out[i]=(GLhandleARB)(uintptr_t)names[i];
    if(count)*count=n;
}
GLhandleARB sgfx_ui_GetHandleARB(void *context,GLenum pname)
{
    if(!sgfx_ui_bind(context))return (GLhandleARB)0;
    if(pname!=GL_PROGRAM_OBJECT_ARB) {sgfx_ui_unsupported(context,601);return (GLhandleARB)0;}
    GLint name=0;glGetIntegerv(GL_CURRENT_PROGRAM,&name);return (GLhandleARB)(uintptr_t)(GLuint)name;
}
void sgfx_ui_Flush(void *context)
{
    static unsigned fl_seen;
    if(++fl_seen<=6) {fprintf(stderr,"UGG EAGL: Flush #%u\n",fl_seen);(void)fflush(stderr);}
    if(sgfx_ui_bind(context)) {
        struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);
        if(m)m->last_dirty_tex=0;
        sgfx_ui_context_flush(context);
    }
}
void sgfx_ui_Finish(void *context) {sgfx_ui_Flush(context);}
void sgfx_ui_FinishObjectAPPLE(void *context,GLenum object,GLint name)
{(void)object;(void)name;sgfx_ui_Flush(context);}
GLboolean sgfx_ui_TestObjectAPPLE(void *context,GLenum object,GLuint name)
{
    (void)object;(void)name;
    if(!sgfx_ui_bind(context))return GL_FALSE;
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);
    if(m)m->last_dirty_tex=0;
    return sgfx_ui_context_flush(context)?GL_TRUE:GL_FALSE;
}
void sgfx_ui_BindTexture(void *context,GLenum target,GLuint name)
{
    sgfx_ui_trace_slot(5,"glBindTexture");
    if(!sgfx_ui_bind(context))return;
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);
    bool first_rect=false;
    if(target==GL_TEXTURE_2D || target==GL_TEXTURE_RECTANGLE) {
        int u=unit(context);if(!m || u<0)return;
        uint64_t bit=1ull<<(unsigned)u;
        if(target==GL_TEXTURE_RECTANGLE) {
            m->texture_rect[u]=name;
            if(name)m->rect_units_mask|=bit; else m->rect_units_mask&=~bit;
            if(name && name<4096u && !(m->rect_init[name>>6]&(1ull<<(name&63u)))) {
                m->rect_init[name>>6]|=1ull<<(name&63u);
                first_rect=true;
            }
        } else {
            m->texture_2d[u]=name;
            if(name)m->tex_units_mask|=bit; else m->tex_units_mask&=~bit;
        }
        target=GL_TEXTURE_2D;
    }
    glBindTexture(target,name);
    if(first_rect) {
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
}
void sgfx_ui_DeleteTextures(void *context,GLsizei count,const GLuint *names)
{
    if(!sgfx_ui_bind(context))return;
    if(count<0 || (count && !names)) {sgfx_ui_unsupported(context,59);return;}
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);if(!m)return;
    for(GLsizei i=0;i<count;i++) {
        if(!sgfx_ui_context_forget(context,names[i]))return;
        if(names[i] && names[i]<4096u)m->rect_init[names[i]>>6]&=~(1ull<<(names[i]&63u));
        if(m->last_dirty_tex==names[i])m->last_dirty_tex=0;
        for(unsigned k=0;k<64u;k++)
            if(m->fbo_map[k].fbo && m->fbo_map[k].is_tex && m->fbo_map[k].color_tex==names[i]) {
                m->fbo_map[k].color_tex=0;m->fbo_map[k].is_tex=false;
            }
        for(unsigned u=0;u<SGFX_UI_UNITS;u++) {
            uint64_t bit=1ull<<u;
            if(m->texture_2d[u]==names[i]) {m->texture_2d[u]=0;m->tex_units_mask&=~bit;}
            if(m->texture_rect[u]==names[i]) {m->texture_rect[u]=0;m->rect_units_mask&=~bit;}
        }
    }
    glDeleteTextures(count,names);
}
struct tex_fmt_seen {unsigned op;GLint oi,ni;GLenum of,ot,nf,nt;};
static void log_tex_fmt(unsigned op,GLenum tgt,GLint oi,GLenum of,GLenum ot,
    GLint ni,GLenum nf,GLenum nt,GLsizei w,GLsizei h)
{
    static struct tex_fmt_seen seen[24];
    static unsigned count;
    for(unsigned i=0;i<count;i++) {
        if(seen[i].op==op && seen[i].oi==oi && seen[i].of==of && seen[i].ot==ot)return;
    }
    if(count<24u) {
        seen[count++]=(struct tex_fmt_seen){op,oi,ni,of,ot,nf,nt};
        fprintf(stderr,"UGG GL TEXFMT #%u op=%u tgt=0x%x int=0x%x->0x%x fmt=0x%x->0x%x type=0x%x->0x%x %dx%d\n",
            count,op,(unsigned)tgt,(unsigned)oi,(unsigned)ni,(unsigned)of,(unsigned)nf,(unsigned)ot,(unsigned)nt,(int)w,(int)h);
        (void)fflush(stderr);
    }
}
static void normalize_tex_fmt(void *context,bool storage,GLint *internal,GLenum *format,GLenum *type)
{
    unsigned api=sgfx_ui_context_api(context);
    if(type) {
        if(*type==0x8367u) *type=GL_UNSIGNED_BYTE;
        else if(api>=3u && *type==0x8d61u) *type=0x140bu;
        else if(api<3u && *type==0x140bu) *type=0x8d61u;
    }
    if(format && *format==0x93a1u) *format=GL_BGRA;
    if(!internal)return;
    if(storage) {
        if(*internal==GL_BGRA) *internal=0x93a1;
        else if(*internal==GL_RGBA) *internal=GL_RGBA8;
        else if(*internal==GL_RGB) *internal=GL_RGB8;
        else if(*internal==0x8c42) *internal=0x8c43;
        return;
    }
    if(*internal==0x803c) *internal=GL_ALPHA;
    else if(*internal==0x8040) *internal=GL_LUMINANCE;
    else if(*internal==0x8045) *internal=GL_LUMINANCE_ALPHA;
    else if(*internal==0x8c40) *internal=GL_RGB;
    else if(*internal==0x93a1) *internal=(format && *format==GL_BGRA)?GL_BGRA:GL_RGBA8;
    if(format && *format==GL_BGRA) {
        if(*internal==GL_RGBA || *internal==GL_RGBA8 || *internal==0x8c42 || *internal==0x8c43)
            *internal=GL_BGRA;
    } else if(api<3u) {
        if(*internal==GL_RGBA8 || *internal==0x8c42 || *internal==0x8c43) *internal=GL_RGBA;
        else if(*internal==GL_RGB8) *internal=GL_RGB;
    }
}
void sgfx_ui_TexImage2D(void *context,GLenum target,GLint level,GLint internal,
    GLsizei width,GLsizei height,GLint border,GLenum format,GLenum type,const void *pixels)
{
    if(!sgfx_ui_bind(context))return;target=sgfx_ui_target(context,target);
    GLint texture=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
    if((target==GL_TEXTURE_2D && !sgfx_ui_context_forget(context,(GLuint)texture)))return;
    GLint oi=internal;GLenum of=format,ot=type;
    normalize_tex_fmt(context,false,&internal,&format,&type);
    log_tex_fmt(1u,target,oi,of,ot,internal,format,type,width,height);
    glTexImage2D(target,level,internal,width,height,border,format,type,pixels);
}
void sgfx_ui_TexSubImage2D(void *context,GLenum target,GLint level,GLint x,GLint y,
    GLsizei width,GLsizei height,GLenum format,GLenum type,const void *pixels)
{
    if(!sgfx_ui_bind(context))return;target=sgfx_ui_target(context,target);
    GLenum of=format,ot=type;
    normalize_tex_fmt(context,false,NULL,&format,&type);
    log_tex_fmt(2u,target,0,of,ot,0,format,type,width,height);
    glTexSubImage2D(target,level,x,y,width,height,format,type,pixels);
}
void sgfx_ui_TexStorage2D(void *context,GLenum target,GLsizei levels,GLenum internalformat,GLsizei width,GLsizei height)
{
    sgfx_ui_trace_slot(1031,"glTexStorage2D");
    if(!sgfx_ui_bind(context))return;target=sgfx_ui_target(context,target);
    GLint texture=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
    if((target==GL_TEXTURE_2D && !sgfx_ui_context_forget(context,(GLuint)texture)))return;
    GLint ni=(GLint)internalformat;
    normalize_tex_fmt(context,true,&ni,NULL,NULL);
    log_tex_fmt(3u,target,(GLint)internalformat,0u,0u,ni,0u,0u,width,height);
    glTexStorage2D(target,levels,(GLenum)ni,width,height);
}
void sgfx_ui_CompressedTexImage2D(void *context,GLenum target,GLint level,GLenum internalformat,
    GLsizei width,GLsizei height,GLint border,GLsizei imageSize,const void *data)
{
    if(!sgfx_ui_bind(context))return;target=sgfx_ui_target(context,target);
    GLint texture=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
    if(target==GL_TEXTURE_2D && !sgfx_ui_context_forget(context,(GLuint)texture))return;
    glCompressedTexImage2D(target,level,internalformat,width,height,border,imageSize,data);
}
void sgfx_ui_CompressedTexSubImage2D(void *context,GLenum target,GLint level,GLint xoffset,GLint yoffset,
    GLsizei width,GLsizei height,GLenum format,GLsizei imageSize,const void *data)
{
    if(!sgfx_ui_bind(context))return;
    glCompressedTexSubImage2D(sgfx_ui_target(context,target),level,xoffset,yoffset,width,height,format,imageSize,data);
}
void sgfx_ui_CopyTexImage2D(void *context,GLenum target,GLint level,GLenum internalformat,
    GLint x,GLint y,GLsizei width,GLsizei height,GLint border)
{
    if(!sgfx_ui_bind(context))return;target=sgfx_ui_target(context,target);
    GLint texture=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
    if(target==GL_TEXTURE_2D && !sgfx_ui_context_forget(context,(GLuint)texture))return;
    GLint ni=(GLint)internalformat;
    normalize_tex_fmt(context,false,&ni,NULL,NULL);
    glCopyTexImage2D(target,level,(GLenum)ni,x,y,width,height,border);
}
void sgfx_ui_CopyTexSubImage2D(void *context,GLenum target,GLint level,GLint xoffset,GLint yoffset,
    GLint x,GLint y,GLsizei width,GLsizei height)
{
    if(!sgfx_ui_bind(context))return;
    glCopyTexSubImage2D(sgfx_ui_target(context,target),level,xoffset,yoffset,x,y,width,height);
}
void sgfx_ui_GenerateMipmapEXT(void *context,GLenum target)
{
    if(!sgfx_ui_bind(context))return;
    glGenerateMipmap(sgfx_ui_target(context,target));
}
void sgfx_ui_TexParameteri(void *context,GLenum target,GLenum pname,GLint value)
{if(sgfx_ui_bind(context))glTexParameteri(sgfx_ui_target(context,target),pname,value);}
void sgfx_ui_TexParameterf(void *context,GLenum target,GLenum pname,GLfloat value)
{if(sgfx_ui_bind(context))glTexParameterf(sgfx_ui_target(context,target),pname,value);}
void sgfx_ui_TexParameterfv(void *context,GLenum target,GLenum pname,const GLfloat *values)
{if(sgfx_ui_bind(context))glTexParameterfv(sgfx_ui_target(context,target),pname,values);}
void sgfx_ui_TexParameteriv(void *context,GLenum target,GLenum pname,const GLint *values)
{if(sgfx_ui_bind(context))glTexParameteriv(sgfx_ui_target(context,target),pname,values);}
void sgfx_ui_GetTexParameterfv(void *context,GLenum target,GLenum pname,GLfloat *values)
{if(sgfx_ui_bind(context))glGetTexParameterfv(sgfx_ui_target(context,target),pname,values);}
void sgfx_ui_GetTexParameteriv(void *context,GLenum target,GLenum pname,GLint *values)
{if(sgfx_ui_bind(context))glGetTexParameteriv(sgfx_ui_target(context,target),pname,values);}
void sgfx_ui_GetTexLevelParameteriv(void *context,GLenum target,GLint level,GLenum pname,GLint *values)
{if(sgfx_ui_bind(context))glGetTexLevelParameteriv(sgfx_ui_target(context,target),level,pname,values);}
void sgfx_ui_FramebufferTexture2DEXT(void *context,GLenum target,GLenum attachment,GLenum textarget,GLuint texture,GLint level)
{
    sgfx_ui_trace_slot(677,"glFramebufferTexture2DEXT");
    if(!sgfx_ui_bind(context))return;
    static unsigned fbo_seen;
    if(++fbo_seen<=6) {
        fprintf(stderr,"UGG EAGL: FboTex2D #%u tgt=0x%x att=0x%x textgt=0x%x tex=%u\n",fbo_seen,target,attachment,textarget,texture);
        (void)fflush(stderr);
    }
    if(textarget==GL_TEXTURE_RECTANGLE)textarget=GL_TEXTURE_2D;
    glFramebufferTexture2D(target,attachment,textarget,texture,level);
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);
    if(m && (target==GL_FRAMEBUFFER || target==0x8ca9u) && attachment==GL_COLOR_ATTACHMENT0 && m->fbo_tracked && m->bound_fbo) {
        m->last_dirty_tex=0;
        unsigned slot=64u;
        for(unsigned k=0;k<64u;k++)if(m->fbo_map[k].fbo==m->bound_fbo) {slot=k;break;}
        if(slot==64u)for(unsigned k=0;k<64u;k++)if(!m->fbo_map[k].fbo) {slot=k;break;}
        if(slot<64u) {
            m->fbo_map[slot].fbo=m->bound_fbo;
            m->fbo_map[slot].color_tex=texture;
            m->fbo_map[slot].is_tex=(texture!=0);
        }
    }
}
void sgfx_ui_BindFramebufferEXT(void *context,GLenum target,GLuint name)
{
    sgfx_ui_trace_slot(672,"glBindFramebufferEXT");
    if(!sgfx_ui_bind(context))return;
    glBindFramebuffer(target,name);
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);
    if(m && (target==GL_FRAMEBUFFER || target==0x8ca9u)) {
        if(!m->fbo_tracked || m->bound_fbo!=name)m->last_dirty_tex=0;
        m->bound_fbo=name;
        m->fbo_tracked=true;
    }
}
void sgfx_ui_DeleteFramebuffersEXT(void *context,GLsizei count,const GLuint *names)
{
    if(!sgfx_ui_bind(context))return;
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);
    if(m && count>0 && names) {
        for(GLsizei i=0;i<count;i++) {
            if(m->bound_fbo==names[i]) {m->bound_fbo=0;m->last_dirty_tex=0;}
            for(unsigned k=0;k<64u;k++)if(m->fbo_map[k].fbo==names[i]) {
                m->fbo_map[k].fbo=0;m->fbo_map[k].color_tex=0;m->fbo_map[k].is_tex=false;
            }
        }
    }
    glDeleteFramebuffers(count,names);
}
void sgfx_ui_ShaderSourceARB(void *context,GLhandleARB object,GLsizei count,const GLcharARB **text,const GLint *length)
{
    sgfx_ui_trace_slot(595,"glShaderSourceARB");
    GLuint name;if(!handle(context,object,&name))return;
    if(count<0 || count>64 || (count && !text)) {sgfx_ui_unsupported(context,595);return;}
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);if(!m)return;
    char samplers[SGFX_UI_RECT_SAMPLERS][SGFX_UI_SHADER_NAME];unsigned n_rect=0;
    char *source=sgfx_ui_shader_source_multi(count,(const char *const *)text,length,samplers,&n_rect);
    if(!source) {
        static unsigned bad_seen;
        if(++bad_seen<=4) {
            fprintf(stderr,"UGG GL SHADER BAD #%u cnt=%d head0=%.120s head1=%.120s\n",
                bad_seen,count,(count>0 && text[0])?text[0]:"",(count>1 && text[1])?text[1]:"");
            (void)fflush(stderr);
        }
        sgfx_ui_unsupported(context,595);return;
    }
    sgfx_ui_mesa_meta_lock(m);struct sgfx_ui_shader_record *shaders=sgfx_ui_mesa_shaders(m);
    unsigned index=SGFX_UI_SHADERS;
    for(unsigned i=0;i<SGFX_UI_SHADERS;i++)if(shaders[i].name==name) {index=i;break;}
    if(index==SGFX_UI_SHADERS)for(unsigned i=0;i<SGFX_UI_SHADERS;i++)if(!shaders[i].name || !glIsShader(shaders[i].name)) {index=i;break;}
    if(index==SGFX_UI_SHADERS) {sgfx_ui_mesa_meta_unlock(m);free(source);sgfx_ui_unsupported(context,595);return;}
    static unsigned sh_seen;
    if(++sh_seen<=6) {
        fprintf(stderr,"UGG GL SHADER #%u shader=%u n_rect=%u rect0='%s' head=%.160s\n",
            sh_seen,name,n_rect,n_rect?samplers[0]:"",source);
        (void)fflush(stderr);
    }
    const GLchar *part=source;glShaderSource(name,1,&part,NULL);free(source);
    shaders[index].name=name;shaders[index].rect_count=n_rect;
    memcpy(shaders[index].sampler,n_rect?samplers[0]:"",sizeof(shaders[index].sampler));
    memcpy(shaders[index].rect_samplers,samplers,sizeof(samplers));
    sgfx_ui_mesa_meta_unlock(m);
}
void sgfx_ui_LinkProgramARB(void *context,GLhandleARB object)
{
    sgfx_ui_trace_slot(599,"glLinkProgramARB");
    GLuint name;if(!handle(context,object,&name))return;
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);if(!m)return;
    sgfx_ui_mesa_meta_lock(m);
    struct sgfx_ui_shader_record *shaders=sgfx_ui_mesa_shaders(m);
    struct sgfx_ui_program_record *programs=sgfx_ui_mesa_programs(m);
    glLinkProgram(name);
    GLint linked=0;glGetProgramiv(name,GL_LINK_STATUS,&linked);
    if(!linked) {
        static unsigned link_fail;
        if(++link_fail<=6) {
            char logbuf[256]={0};GLsizei llen=0;
            glGetProgramInfoLog(name,(GLsizei)sizeof(logbuf)-1,&llen,logbuf);
            fprintf(stderr,"UGG EAGL: LinkProgram FAIL #%u prog=%u: %.200s\n",link_fail,name,logbuf);
            (void)fflush(stderr);
        }
        sgfx_ui_mesa_meta_unlock(m);return;
    }
    GLuint attached[64];GLsizei count=0;glGetAttachedShaders(name,64,&count,attached);
    if(count<0 || count>64) {sgfx_ui_mesa_meta_unlock(m);sgfx_ui_unsupported(context,597);return;}
    char unique[SGFX_UI_RECT_SAMPLERS][SGFX_UI_SHADER_NAME];unsigned n_rect=0;
    for(GLsizei i=0;i<count;i++) {
        for(unsigned s=0;s<SGFX_UI_SHADERS;s++) {
            if(shaders[s].name!=attached[i])continue;
            unsigned sc=shaders[s].rect_count;
            if(!sc && shaders[s].sampler[0])sc=1;
            for(unsigned k=0;k<sc;k++) {
                const char *sname=(k==0 && !shaders[s].rect_count)?shaders[s].sampler:shaders[s].rect_samplers[k];
                if(!sname[0])continue;
                unsigned f=0;while(f<n_rect && strcmp(unique[f],sname))f++;
                if(f==n_rect) {
                    if(n_rect>=SGFX_UI_RECT_SAMPLERS) {sgfx_ui_mesa_meta_unlock(m);sgfx_ui_unsupported(context,597);return;}
                    memcpy(unique[n_rect++],sname,SGFX_UI_SHADER_NAME);
                }
            }
        }
    }
    unsigned index=SGFX_UI_SHADERS;
    for(unsigned i=0;i<SGFX_UI_SHADERS;i++)if(programs[i].name==name) {index=i;break;}
    if(index==SGFX_UI_SHADERS)for(unsigned i=0;i<SGFX_UI_SHADERS;i++)if(!programs[i].name || !glIsProgram(programs[i].name)) {index=i;break;}
    if(index==SGFX_UI_SHADERS) {sgfx_ui_mesa_meta_unlock(m);sgfx_ui_unsupported(context,597);return;}
    programs[index].name=name;programs[index].scale=programs[index].sampler=-1;programs[index].rect_count=n_rect;
    for(unsigned k=0;k<SGFX_UI_RECT_SAMPLERS;k++)programs[index].scales[k]=programs[index].samplers[k]=-1;
    for(unsigned k=0;k<n_rect;k++) {
        char uname[SGFX_UI_SHADER_NAME+24];
        if(k==0)snprintf(uname,sizeof(uname),"sgfx_rect_scale");
        else snprintf(uname,sizeof(uname),"sgfx_rect_scale_%s",unique[k]);
        programs[index].scales[k]=glGetUniformLocation(name,uname);
        programs[index].samplers[k]=glGetUniformLocation(name,unique[k]);
    }
    if(n_rect>0) {
        programs[index].scale=programs[index].scales[0];
        programs[index].sampler=programs[index].samplers[0];
        if(m->group)__atomic_store_n(&m->group->any_rect_program,true,__ATOMIC_RELEASE);
        else m->any_rect_program=true;
    }
    if(m->group) {
        if(!__atomic_add_fetch(&m->group->meta_gen,1u,__ATOMIC_RELEASE))
            __atomic_store_n(&m->group->meta_gen,1u,__ATOMIC_RELEASE);
    } else if(!++m->meta_gen)m->meta_gen=1u;
    m->last_prog_gen=0;
    sgfx_ui_mesa_meta_unlock(m);
}
static bool before_draw(void *context)
{
    if(!sgfx_ui_bind(context))return false;
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);if(!m)return false;
    bool has_rect=m->group?__atomic_load_n(&m->group->any_rect_program,__ATOMIC_ACQUIRE):m->any_rect_program;
    if(!has_rect && !m->rect_units_mask) {
        uint64_t mask=m->tex_units_mask;
        while(mask) {
            unsigned u=(unsigned)__builtin_ctzll(mask);
            mask&=mask-1ull;
            uint32_t tex=m->texture_2d[u];
            if(tex) {
                if(tex==m->last_dirty_tex)m->last_dirty_tex=0;
                if(!sgfx_ui_context_refresh(context,tex))return false;
            }
        }
        return true;
    }
    GLint program=0;
    glGetIntegerv(GL_CURRENT_PROGRAM,&program);
    unsigned rect_count=0;GLint scales[SGFX_UI_RECT_SAMPLERS],samplers[SGFX_UI_RECT_SAMPLERS];
    uint32_t cur_gen=m->group?__atomic_load_n(&m->group->meta_gen,__ATOMIC_ACQUIRE):m->meta_gen;
    if(program>0 && (uint32_t)program==m->last_prog_name && cur_gen!=0u && m->last_prog_gen==cur_gen) {
        rect_count=m->last_prog_rect_count;
        for(unsigned k=0;k<rect_count && k<SGFX_UI_RECT_SAMPLERS;k++) {
            scales[k]=m->last_prog_scales[k];samplers[k]=m->last_prog_samplers[k];
        }
    } else if(program>0) {
        sgfx_ui_mesa_meta_lock(m);struct sgfx_ui_program_record *programs=sgfx_ui_mesa_programs(m);
        cur_gen=m->group?m->group->meta_gen:m->meta_gen;
        for(unsigned i=0;i<SGFX_UI_SHADERS;i++) {
            if(programs[i].name==(uint32_t)program) {
                rect_count=programs[i].rect_count;
                if(!rect_count && programs[i].scale>=0) {
                    rect_count=1;scales[0]=programs[i].scale;samplers[0]=programs[i].sampler;
                } else {
                    for(unsigned k=0;k<rect_count && k<SGFX_UI_RECT_SAMPLERS;k++) {
                        scales[k]=programs[i].scales[k];samplers[k]=programs[i].samplers[k];
                    }
                }
                break;
            }
        }
        sgfx_ui_mesa_meta_unlock(m);
        if(cur_gen!=0u) {
            m->last_prog_name=(uint32_t)program;
            m->last_prog_gen=cur_gen;
            m->last_prog_rect_count=rect_count;
            for(unsigned k=0;k<rect_count && k<SGFX_UI_RECT_SAMPLERS;k++) {
                m->last_prog_scales[k]=scales[k];m->last_prog_samplers[k]=samplers[k];
            }
        } else {
            m->last_prog_name=0;
            m->last_prog_gen=0;
        }
    }
    if(!rect_count && !m->rect_units_mask) {
        uint64_t mask=m->tex_units_mask;
        while(mask) {
            unsigned u=(unsigned)__builtin_ctzll(mask);
            mask&=mask-1ull;
            uint32_t tex=m->texture_2d[u];
            if(tex) {
                if(tex==m->last_dirty_tex)m->last_dirty_tex=0;
                if(!sgfx_ui_context_refresh(context,tex))return false;
            }
        }
        return true;
    }
    GLint active=0;
    glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
    GLint rect_units[SGFX_UI_RECT_SAMPLERS];
    uint64_t rect_unit_mask=0;
    for(unsigned k=0;k<rect_count;k++) {
        rect_units[k]=-1;
        if(scales[k]<0)continue;
        if(samplers[k]<0) {sgfx_ui_unsupported(context,65);return false;}
        glGetUniformiv((GLuint)program,samplers[k],&rect_units[k]);
        if(rect_units[k]<0 || (unsigned)rect_units[k]>=SGFX_UI_UNITS) {sgfx_ui_unsupported(context,65);return false;}
        rect_unit_mask|=1ull<<(unsigned)rect_units[k];
    }
    uint64_t umask=m->tex_units_mask|m->rect_units_mask|rect_unit_mask;
    bool changed_active=false;
    while(umask) {
        unsigned u=(unsigned)__builtin_ctzll(umask);
        umask&=umask-1ull;
        if(m->texture_2d[u]) {
            if(m->texture_2d[u]==m->last_dirty_tex)m->last_dirty_tex=0;
            if(!sgfx_ui_context_refresh(context,m->texture_2d[u])) {
                if(changed_active)glActiveTexture((GLenum)active);
                return false;
            }
        }
        if(m->texture_rect[u]) {
            if(m->texture_rect[u]==m->last_dirty_tex)m->last_dirty_tex=0;
            if(!sgfx_ui_context_refresh(context,m->texture_rect[u])) {
                if(changed_active)glActiveTexture((GLenum)active);
                return false;
            }
        }
        GLint matched_scale=-1;
        for(unsigned k=0;k<rect_count;k++)if(rect_units[k]==(GLint)u && scales[k]>=0) {matched_scale=scales[k];break;}
        uint32_t bound_tex=(matched_scale>=0 && m->texture_rect[u])?m->texture_rect[u]:m->texture_2d[u];
        glActiveTexture(GL_TEXTURE0+u);changed_active=true;
        glBindTexture(GL_TEXTURE_2D,bound_tex);
        for(unsigned k=0;k<rect_count;k++) {
            if(rect_units[k]!=(GLint)u || scales[k]<0)continue;
            GLint width=0,height=0;
            if(bound_tex) {
                glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);
                glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&height);
            }
            if(width<=0 || height<=0) {
                glUniform2f(scales[k],1.0f,1.0f);
                continue;
            }
            glUniform2f(scales[k],1.0f/(GLfloat)width,1.0f/(GLfloat)height);
        }
    }
    if(changed_active)glActiveTexture((GLenum)active);
    return true;
}
static void after_draw(void *context)
{
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);
    if(m && m->fbo_tracked) {
        uint32_t fbo=m->bound_fbo;
        if(!fbo)return;
        for(unsigned k=0;k<64u;k++) {
            if(m->fbo_map[k].fbo==fbo) {
                if(!m->fbo_map[k].is_tex || !m->fbo_map[k].color_tex)return;
                uint32_t tex=m->fbo_map[k].color_tex;
                if(tex==m->last_dirty_tex)return;
                if(sgfx_ui_context_dirty(context,tex))m->last_dirty_tex=tex;
                return;
            }
        }
    }
    GLint fbo=0,type=0,name=0;glGetIntegerv(GL_FRAMEBUFFER_BINDING,&fbo);
    if(fbo) {
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,&type);
        if(type==GL_TEXTURE || type==GL_RENDERBUFFER)
            glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,&name);
    }
    static unsigned draw_seen;
    if(++draw_seen<=8) {
        fprintf(stderr,"UGG EAGL: after_draw #%u fbo=%d type=0x%x name=%d\n",draw_seen,(int)fbo,(unsigned)type,(int)name);
        (void)fflush(stderr);
    }
    if(!fbo || type!=GL_TEXTURE)return;
    if(name>0)sgfx_ui_context_dirty(context,(GLuint)name);
}
static const char ca_zero_vs[]=
    "#version 300 es\n"
    "uniform highp mat4 vertex_matrix;\n"
    "in highp vec4 vertex_position;\n"
    "in highp vec4 vertex_color;\n"
    "in highp vec2 vertex_texcoord0;\n"
    "out highp vec4 color;\n"
    "out highp vec2 texcoord;\n"
    "void main() {\n"
    "  gl_Position = vertex_matrix * vertex_position;\n"
    "  color = vertex_color;\n"
    "  texcoord = vertex_texcoord0;\n"
    "}\n";
static const char ca_plain_fs[]=
    "#version 300 es\n"
    "uniform highp sampler2D texture0;\n"
    "uniform highp vec2 u_tex_inv;\n"
    "uniform highp float textured;\n"
    "in highp vec4 color;\n"
    "in highp vec2 texcoord;\n"
    "out highp vec4 result;\n"
    "void main() {\n"
    "  result = textured > 0.5 ? color * texture(texture0, texcoord * u_tex_inv) : color;\n"
    "}\n";
static const char ca_table_fs[]=
    "#version 300 es\n"
    "uniform highp sampler2D texture0;\n"
    "uniform highp sampler2D table;\n"
    "uniform highp vec2 u_tex_inv;\n"
    "in highp vec4 color;\n"
    "in highp vec2 texcoord;\n"
    "out highp vec4 result;\n"
    "const highp float white = 0.284, amount = 1.0, overlay = 0.31;\n"
    "void main() {\n"
    "  highp vec4 behind = texture(texture0, texcoord * u_tex_inv);\n"
    "  highp vec4 entry = texture(table, vec2(dot(behind.rgb, vec3(0.2125, 0.7154, 0.0721)), 0.5));\n"
    "  highp vec4 bar = clamp(entry + vec4(vec3(white), 1.0), 0.0, 1.0) * amount;\n"
    "  highp vec4 under = behind * (1.0 - bar.a) + bar;\n"
    "  highp vec4 over = under * overlay;\n"
    "  highp vec3 dark = 2.0 * under.rgb * over.rgb;\n"
    "  highp vec3 light = over.a * under.a - 2.0 * (under.a - under.rgb) * (over.a - over.rgb);\n"
    "  highp vec3 both = mix(dark, light, step(under.a * 0.5, under.rgb));\n"
    "  highp float opacity = over.a + under.a * (1.0 - over.a);\n"
    "  result = vec4(clamp(both + over.rgb * (1.0 - under.a) + under.rgb * (1.0 - over.a), 0.0, opacity), opacity);\n"
    "}\n";
static const char ca_masking_fs[]=
    "#version 300 es\n"
    "uniform highp sampler2D texture0;\n"
    "uniform highp vec2 u_tex_inv;\n"
    "uniform highp vec4 colours[5];\n"
    "in highp vec4 color;\n"
    "in highp vec2 texcoord;\n"
    "out highp vec4 result;\n"
    "void main() {\n"
    "  highp vec4 s = color * texture(texture0, texcoord * u_tex_inv);\n"
    "  result = clamp(s.r * colours[0] + s.g * colours[1] + s.b * colours[2] + s.a * colours[3] + colours[4], 0.0, 1.0);\n"
    "}\n";
static const char ca_vibrant_fs[]=
    "#version 300 es\n"
    "uniform highp sampler2D texture0;\n"
    "uniform highp sampler2D behind_tex;\n"
    "uniform highp vec2 u_tex_inv;\n"
    "uniform highp vec2 u_fb_inv;\n"
    "uniform highp vec4 colours[5];\n"
    "in highp vec4 color;\n"
    "in highp vec2 texcoord;\n"
    "out highp vec4 result;\n"
    "void main() {\n"
    "  highp vec4 layer = color * texture(texture0, texcoord * u_tex_inv);\n"
    "  highp vec4 behind = texture(behind_tex, gl_FragCoord.xy * u_fb_inv);\n"
    "  highp vec4 s = behind;\n"
    "  s.rgb = s.rgb / max(s.a, 0.005);\n"
    "  s = s.r * colours[0] + s.g * colours[1] + s.b * colours[2] + s.a * colours[3] + colours[4];\n"
    "  s.a = clamp(s.a, 0.0, 1.0);\n"
    "  s.rgb = clamp(s.rgb * s.a, 0.0, 1.0);\n"
    "  result = mix(behind, s, layer.a);\n"
    "}\n";
static const char ca_box_fs[]=
    "#version 300 es\n"
    "uniform highp sampler2D texture0;\n"
    "uniform highp vec2 u_tex_inv;\n"
    "uniform highp vec2 places[4];\n"
    "in highp vec4 color;\n"
    "in highp vec2 texcoord;\n"
    "out highp vec4 result;\n"
    "void main() {\n"
    "  highp vec2 middle = texcoord * u_tex_inv;\n"
    "  highp vec4 sum = vec4(0.0);\n"
    "  for (int i = 0; i < 4; i++) {\n"
    "    sum += texture(texture0, middle + places[i]) + texture(texture0, middle - places[i]);\n"
    "    sum += texture(texture0, middle + places[i] * vec2(1.0, -1.0)) + texture(texture0, middle + places[i] * vec2(-1.0, 1.0));\n"
    "  }\n"
    "  result = sum * 0.0625;\n"
    "}\n";
static const char ca_blur4_fs[]=
    "#version 300 es\n"
    "uniform highp sampler2D texture0;\n"
    "uniform highp vec2 u_tex_inv;\n"
    "uniform highp vec2 places[4];\n"
    "in highp vec4 color;\n"
    "in highp vec2 texcoord;\n"
    "out highp vec4 result;\n"
    "void main() {\n"
    "  highp vec2 middle = texcoord * u_tex_inv;\n"
    "  result = 0.25 * (texture(texture0, middle + places[0]) + texture(texture0, middle + places[1]) +\n"
    "      texture(texture0, middle + places[2]) + texture(texture0, middle + places[3]));\n"
    "}\n";
static GLuint ca_build_prog(const char *fs_src,const char *tag)
{
    GLuint vs=glCreateShader(GL_VERTEX_SHADER),fs=glCreateShader(GL_FRAGMENT_SHADER);
    if(!vs || !fs) {if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);return 0;}
    const GLchar *vpart=ca_zero_vs,*fpart=fs_src;
    glShaderSource(vs,1,&vpart,NULL);glCompileShader(vs);
    glShaderSource(fs,1,&fpart,NULL);glCompileShader(fs);
    GLint vok=0,fok=0;glGetShaderiv(vs,GL_COMPILE_STATUS,&vok);glGetShaderiv(fs,GL_COMPILE_STATUS,&fok);
    if(!vok || !fok) {
        char logbuf[256]={0};
        if(!vok)glGetShaderInfoLog(vs,(GLsizei)sizeof(logbuf)-1,NULL,logbuf);
        else glGetShaderInfoLog(fs,(GLsizei)sizeof(logbuf)-1,NULL,logbuf);
        fprintf(stderr,"UGG CA ZERO: shader compile FAIL (%s): %.200s\n",tag,logbuf);
        (void)fflush(stderr);
        glDeleteShader(vs);glDeleteShader(fs);return 0;
    }
    GLuint p=glCreateProgram();
    if(!p) {glDeleteShader(vs);glDeleteShader(fs);return 0;}
    glAttachShader(p,vs);glAttachShader(p,fs);
    glBindAttribLocation(p,0,"vertex_position");
    glBindAttribLocation(p,1,"vertex_color");
    glBindAttribLocation(p,2,"vertex_texcoord0");
    glLinkProgram(p);
    glDeleteShader(vs);glDeleteShader(fs);
    GLint linked=0;glGetProgramiv(p,GL_LINK_STATUS,&linked);
    if(!linked) {
        char logbuf[256]={0};glGetProgramInfoLog(p,(GLsizei)sizeof(logbuf)-1,NULL,logbuf);
        fprintf(stderr,"UGG CA ZERO: prog link FAIL (%s): %.200s\n",tag,logbuf);
        (void)fflush(stderr);
        glDeleteProgram(p);return 0;
    }
    return p;
}
static uint32_t current_color_tex(struct sgfx_ui_mesa *m)
{
    if(m->fbo_tracked) {
        if(!m->bound_fbo)return 0u;
        for(unsigned k=0;k<64u;k++) {
            if(m->fbo_map[k].fbo==m->bound_fbo)return m->fbo_map[k].is_tex?m->fbo_map[k].color_tex:0u;
        }
    }
    GLint fbo=0,type=0,name=0;glGetIntegerv(GL_FRAMEBUFFER_BINDING,&fbo);
    if(fbo) {
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,&type);
        if(type==GL_TEXTURE)glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,&name);
    }
    return name>0?(uint32_t)name:0u;
}
struct ca_zero_state {
    bool active,restored_blend,restored_unit0,restored_unit1,restored_active;
    GLint att[3];
    GLenum prev_active;
    uint32_t prev_unit0_tex,prev_unit1_tex;
};
/* Returns 1 if a synthesized CA filter program was bound, 0 if caller has a real
 * GL program, or -1 if this program==0 draw must be skipped (e.g. self-read). */
static int ca_zero_draw_begin(void *context,struct ca_zero_state *st)
{
    memset(st,0,sizeof(*st));
    if(!sgfx_ui_bind(context))return -1;
    struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);if(!m)return -1;
    if(m->current_program!=0u)return 0;
    if(sgfx_ui_context_api(context)<3u || m->ca_progs_failed)return -1;
    uint32_t tex0=m->texture_rect[0]?m->texture_rect[0]:m->texture_2d[0];
    uint32_t tex1=m->texture_rect[1]?m->texture_rect[1]:m->texture_2d[1];
    uint32_t ctex=current_color_tex(m);
    /* Never read the exact texture currently attached as color target (edr=61, vrd=38). */
    if(!tex0 || (ctex!=0u && ctex==tex0))return -1;
    if(tex0==m->last_dirty_tex)m->last_dirty_tex=0;
    if(!sgfx_ui_context_refresh(context,tex0))return -1;
    if(tex1) {
        if(tex1==m->last_dirty_tex)m->last_dirty_tex=0;
        if(!sgfx_ui_context_refresh(context,tex1))return -1;
    }
    int cur_u=unit(context);
    st->prev_active=(cur_u>=0)?(GLenum)(GL_TEXTURE0+(unsigned)cur_u):GL_TEXTURE0;
    st->prev_unit0_tex=m->texture_2d[0];
    st->prev_unit1_tex=m->texture_2d[1];
    glActiveTexture(GL_TEXTURE0);st->restored_active=true;
    glBindTexture(GL_TEXTURE_2D,tex0);st->restored_unit0=true;
    GLint tw=0,th=0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&tw);
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&th);
    float inv_w=(tw>0)?(1.0f/(float)tw):1.0f;
    float inv_h=(th>0)?(1.0f/(float)th):1.0f;
    static const float identity[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    const float *mat=m->has_last_matrix?m->last_matrix:identity;
    unsigned fn=ugg_ca_current_function();
    float vals[20];uint8_t vcnt=0;
    bool has_vals=ugg_ca_get_uniforms(fn,vals,&vcnt);
    GLuint prog=0;
    const char *mode_name="plain";
    if(fn==28u && has_vals && vcnt==8u) { /* ds8: 8x downsample 16-tap box blur */
        if(!m->ca_box) {
            m->ca_box=ca_build_prog(ca_box_fs,"ds8");
            if(m->ca_box) {
                m->ca_box_mat=glGetUniformLocation(m->ca_box,"vertex_matrix");
                m->ca_box_inv=glGetUniformLocation(m->ca_box,"u_tex_inv");
                m->ca_box_pl=glGetUniformLocation(m->ca_box,"places");
                glUseProgram(m->ca_box);glUniform1i(glGetUniformLocation(m->ca_box,"texture0"),0);
            }
        }
        if(m->ca_box) {
            prog=m->ca_box;mode_name="ds8";
            glUseProgram(prog);
            glUniformMatrix4fv(m->ca_box_mat,1,0,mat);
            glUniform2f(m->ca_box_inv,inv_w,inv_h);
            glUniform2fv(m->ca_box_pl,4,vals);
        }
    } else if(fn==40u && has_vals && vcnt==8u) { /* sb3: 4-tap shadow blur */
        if(!m->ca_blur4) {
            m->ca_blur4=ca_build_prog(ca_blur4_fs,"sb3");
            if(m->ca_blur4) {
                m->ca_blur4_mat=glGetUniformLocation(m->ca_blur4,"vertex_matrix");
                m->ca_blur4_inv=glGetUniformLocation(m->ca_blur4,"u_tex_inv");
                m->ca_blur4_pl=glGetUniformLocation(m->ca_blur4,"places");
                glUseProgram(m->ca_blur4);glUniform1i(glGetUniformLocation(m->ca_blur4,"texture0"),0);
            }
        }
        if(m->ca_blur4) {
            prog=m->ca_blur4;mode_name="sb3";
            glUseProgram(prog);
            glUniformMatrix4fv(m->ca_blur4_mat,1,0,mat);
            glUniform2f(m->ca_blur4_inv,inv_w,inv_h);
            glUniform2fv(m->ca_blur4_pl,4,vals);
        }
    } else if(fn==20u && has_vals && vcnt==20u) { /* c4p: premultiplied colorMatrix */
        if(!m->ca_masking) {
            m->ca_masking=ca_build_prog(ca_masking_fs,"c4p");
            if(m->ca_masking) {
                m->ca_mask_mat=glGetUniformLocation(m->ca_masking,"vertex_matrix");
                m->ca_mask_inv=glGetUniformLocation(m->ca_masking,"u_tex_inv");
                m->ca_mask_col=glGetUniformLocation(m->ca_masking,"colours");
                glUseProgram(m->ca_masking);glUniform1i(glGetUniformLocation(m->ca_masking,"texture0"),0);
            }
        }
        if(m->ca_masking) {
            prog=m->ca_masking;mode_name="c4p";
            glUseProgram(prog);
            glUniformMatrix4fv(m->ca_mask_mat,1,0,mat);
            glUniform2f(m->ca_mask_inv,inv_w,inv_h);
            glUniform4fv(m->ca_mask_col,5,vals);
        }
    } else if(fn==45u && has_vals && vcnt==20u && ctex!=0u) { /* vcm: vibrantColorMatrix */
        if(!m->ca_vibrant) {
            m->ca_vibrant=ca_build_prog(ca_vibrant_fs,"vcm");
            if(m->ca_vibrant) {
                m->ca_vib_mat=glGetUniformLocation(m->ca_vibrant,"vertex_matrix");
                m->ca_vib_inv=glGetUniformLocation(m->ca_vibrant,"u_tex_inv");
                m->ca_vib_fbinv=glGetUniformLocation(m->ca_vibrant,"u_fb_inv");
                m->ca_vib_col=glGetUniformLocation(m->ca_vibrant,"colours");
                glUseProgram(m->ca_vibrant);
                glUniform1i(glGetUniformLocation(m->ca_vibrant,"texture0"),0);
                glUniform1i(glGetUniformLocation(m->ca_vibrant,"behind_tex"),1);
            }
        }
        if(m->ca_vibrant) {
            glActiveTexture(GL_TEXTURE0+1);st->restored_unit1=true;
            glBindTexture(GL_TEXTURE_2D,ctex);
            GLint fbw=0,fbh=0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&fbw);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&fbh);
            if(fbw>0 && fbh>0 && fbw<=4096 && fbh<=4096) {
                if(!m->ca_behind_tex)glGenTextures(1,&m->ca_behind_tex);
                glBindTexture(GL_TEXTURE_2D,m->ca_behind_tex);
                if(m->ca_behind_w!=(uint32_t)fbw || m->ca_behind_h!=(uint32_t)fbh) {
                    GLint saved_pbo=0;
                    glGetIntegerv(0x88efu/*GL_PIXEL_UNPACK_BUFFER_BINDING*/,&saved_pbo);
                    if(saved_pbo)glBindBuffer(0x88ecu/*GL_PIXEL_UNPACK_BUFFER*/,0);
                    glTexImage2D(GL_TEXTURE_2D,0,0x8058/*GL_RGBA8*/,fbw,fbh,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                    if(saved_pbo)glBindBuffer(0x88ecu,(GLuint)saved_pbo);
                    m->ca_behind_w=(uint32_t)fbw;m->ca_behind_h=(uint32_t)fbh;
                }
                GLint cx=0,cy=0,cw=fbw,ch=fbh;
                if(glIsEnabled(GL_SCISSOR_TEST)) {
                    GLint sb[4]={0,0,0,0};glGetIntegerv(GL_SCISSOR_BOX,sb);
                    GLint x0=sb[0]<0?0:sb[0],y0=sb[1]<0?0:sb[1];
                    GLint x1=sb[0]+sb[2]>fbw?fbw:sb[0]+sb[2];
                    GLint y1=sb[1]+sb[3]>fbh?fbh:sb[1]+sb[3];
                    cx=x0;cy=y0;cw=x1-x0;ch=y1-y0;
                }
                if(cw>0 && ch>0) {
                    GLint saved_rfbo=0,draw_fbo=0;
                    glGetIntegerv(0x8caau/*GL_READ_FRAMEBUFFER_BINDING*/,&saved_rfbo);
                    glGetIntegerv(0x8ca6u/*GL_DRAW_FRAMEBUFFER_BINDING*/,&draw_fbo);
                    if(draw_fbo!=saved_rfbo)glBindFramebuffer(0x8ca8u/*GL_READ_FRAMEBUFFER*/,(GLuint)draw_fbo);
                    glCopyTexSubImage2D(GL_TEXTURE_2D,0,cx,cy,cx,cy,cw,ch);
                    if(draw_fbo!=saved_rfbo)glBindFramebuffer(0x8ca8u,(GLuint)saved_rfbo);
                    prog=m->ca_vibrant;mode_name="vcm";
                    glUseProgram(prog);
                    glUniformMatrix4fv(m->ca_vib_mat,1,0,mat);
                    glUniform2f(m->ca_vib_inv,inv_w,inv_h);
                    glUniform2f(m->ca_vib_fbinv,1.0f/(float)fbw,1.0f/(float)fbh);
                    glUniform4fv(m->ca_vib_col,5,vals);
                    if(glIsEnabled(GL_BLEND)) {glDisable(GL_BLEND);st->restored_blend=true;}
                }
            }
            if(!prog) {
                /* Do not fall back to drawing the raw vibrant mask as a red veil. */
                glUseProgram(0);
                if(st->restored_unit1) {glActiveTexture(GL_TEXTURE0+1);glBindTexture(GL_TEXTURE_2D,st->prev_unit1_tex);}
                if(st->restored_unit0) {glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,st->prev_unit0_tex);}
                if(st->restored_active)glActiveTexture(st->prev_active);
                return -1;
            }
        }
    }
    if(!prog) {
        GLint rows=0;
        if(tex1) {
            glActiveTexture(GL_TEXTURE0+1);st->restored_unit1=true;
            glBindTexture(GL_TEXTURE_2D,tex1);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&rows);
        }
        if(rows==1) {
            if(!m->ca_table) {
                m->ca_table=ca_build_prog(ca_table_fs,"table");
                if(m->ca_table) {
                    m->ca_table_mat=glGetUniformLocation(m->ca_table,"vertex_matrix");
                    m->ca_table_inv=glGetUniformLocation(m->ca_table,"u_tex_inv");
                    glUseProgram(m->ca_table);
                    glUniform1i(glGetUniformLocation(m->ca_table,"texture0"),0);
                    glUniform1i(glGetUniformLocation(m->ca_table,"table"),1);
                }
            }
            if(m->ca_table) {
                prog=m->ca_table;mode_name="table";
                glUseProgram(prog);
                glUniformMatrix4fv(m->ca_table_mat,1,0,mat);
                glUniform2f(m->ca_table_inv,inv_w,inv_h);
            }
        } else {
            if(!m->ca_plain) {
                m->ca_plain=ca_build_prog(ca_plain_fs,"plain");
                if(m->ca_plain) {
                    m->ca_plain_mat=glGetUniformLocation(m->ca_plain,"vertex_matrix");
                    m->ca_plain_inv=glGetUniformLocation(m->ca_plain,"u_tex_inv");
                    m->ca_plain_texed=glGetUniformLocation(m->ca_plain,"textured");
                    glUseProgram(m->ca_plain);
                    glUniform1i(glGetUniformLocation(m->ca_plain,"texture0"),0);
                }
            }
            if(m->ca_plain) {
                prog=m->ca_plain;mode_name="plain";
                glUseProgram(prog);
                glUniformMatrix4fv(m->ca_plain_mat,1,0,mat);
                glUniform2f(m->ca_plain_inv,inv_w,inv_h);
                glUniform1f(m->ca_plain_texed,1.0f);
            }
        }
    }
    if(!prog) {
        m->ca_progs_failed=true;
        if(st->restored_unit1) {glActiveTexture(GL_TEXTURE0+1);glBindTexture(GL_TEXTURE_2D,st->prev_unit1_tex);}
        if(st->restored_unit0) {glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,st->prev_unit0_tex);}
        if(st->restored_active)glActiveTexture(st->prev_active);
        return -1;
    }
    for(GLuint i=0;i<3u;i++) {
        glGetVertexAttribiv(i,GL_VERTEX_ATTRIB_ARRAY_ENABLED,&st->att[i]);
        if(!st->att[i])glEnableVertexAttribArray(i);
    }
    {
        static uint64_t seen_lo,seen_hi;
        unsigned k=fn<96u?fn:95u;
        uint64_t *slot=(k<64u)?&seen_lo:&seen_hi;
        uint64_t bit=1ull<<(k&63u);
        if(!(*slot & bit)) {
            *slot|=bit;
            fprintf(stderr,"UGG CA ZERO: fn=%u vals=%u tex0=%u(%dx%d) tex1=%u ctex=%u mode=%s\n",
                fn,(unsigned)vcnt,tex0,(int)tw,(int)th,tex1,ctex,mode_name);
            (void)fflush(stderr);
        }
    }
    st->active=true;
    return 1;
}
static void ca_zero_draw_end(const struct ca_zero_state *st)
{
    if(!st || !st->active)return;
    for(GLuint i=0;i<3u;i++) {
        if(!st->att[i])glDisableVertexAttribArray(i);
    }
    if(st->restored_unit1) {glActiveTexture(GL_TEXTURE0+1);glBindTexture(GL_TEXTURE_2D,st->prev_unit1_tex);}
    if(st->restored_unit0) {glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,st->prev_unit0_tex);}
    if(st->restored_active)glActiveTexture(st->prev_active);
    if(st->restored_blend)glEnable(GL_BLEND);
    glUseProgram(0);
}
void sgfx_ui_DrawArrays(void *context,GLenum mode,GLint first,GLsizei count)
{
    struct ca_zero_state zst;
    int zr=ca_zero_draw_begin(context,&zst);
    if(zr>0) {glDrawArrays(mode,first,count);ca_zero_draw_end(&zst);after_draw(context);}
    else if(zr==0 && before_draw(context)) {glDrawArrays(mode,first,count);after_draw(context);}
}
void sgfx_ui_DrawElements(void *context,GLenum mode,GLsizei count,GLenum type,const void *indices)
{
    struct ca_zero_state zst;
    int zr=ca_zero_draw_begin(context,&zst);
    if(zr>0) {glDrawElements(mode,count,type,indices);ca_zero_draw_end(&zst);after_draw(context);}
    else if(zr==0 && before_draw(context)) {glDrawElements(mode,count,type,indices);after_draw(context);}
}
void sgfx_ui_DrawArraysInstanced(void *context,GLenum mode,GLint first,GLsizei count,GLsizei instances)
{if(before_draw(context)) {glDrawArraysInstanced(mode,first,count,instances);after_draw(context);}}
void sgfx_ui_DrawElementsInstanced(void *context,GLenum mode,GLsizei count,GLenum type,const void *indices,GLsizei instances)
{if(before_draw(context)) {glDrawElementsInstanced(mode,count,type,indices,instances);after_draw(context);}}
void sgfx_ui_Clear(void *context,GLbitfield mask)
{if(sgfx_ui_bind(context)) {glClear(mask);after_draw(context);}}
void sgfx_ui_ClearBufferiv(void *context,GLenum buffer,GLint draw,const GLint *value)
{if(sgfx_ui_bind(context)) {glClearBufferiv(buffer,draw,value);after_draw(context);}}
void sgfx_ui_ClearBufferuiv(void *context,GLenum buffer,GLint draw,const GLuint *value)
{if(sgfx_ui_bind(context)) {glClearBufferuiv(buffer,draw,value);after_draw(context);}}
void sgfx_ui_ClearBufferfv(void *context,GLenum buffer,GLint draw,const GLfloat *value)
{if(sgfx_ui_bind(context)) {glClearBufferfv(buffer,draw,value);after_draw(context);}}
void sgfx_ui_ClearBufferfi(void *context,GLenum buffer,GLint draw,GLfloat depth,GLint stencil)
{if(sgfx_ui_bind(context)) {glClearBufferfi(buffer,draw,depth,stencil);after_draw(context);}}
void sgfx_ui_DrawRangeElements(void *context,GLenum mode,GLuint start,GLuint end,GLsizei count,GLenum type,const void *indices)
{
    struct ca_zero_state zst;
    int zr=ca_zero_draw_begin(context,&zst);
    if(zr>0) {glDrawRangeElements(mode,start,end,count,type,indices);ca_zero_draw_end(&zst);after_draw(context);}
    else if(zr==0 && before_draw(context)) {glDrawRangeElements(mode,start,end,count,type,indices);after_draw(context);}
}
void sgfx_ui_BlitFramebufferEXT(void *context,GLint srcX0,GLint srcY0,GLint srcX1,GLint srcY1,
    GLint dstX0,GLint dstY0,GLint dstX1,GLint dstY1,GLbitfield mask,GLenum filter)
{
    sgfx_ui_trace_slot(755,"glBlitFramebufferEXT");
    if(!sgfx_ui_bind(context))return;
    if(sgfx_ui_context_api(context)>=3u) {
        GLint rfbo=0,rtype=0,rname=0;
        glGetIntegerv(0x8caau/*GL_READ_FRAMEBUFFER_BINDING*/,&rfbo);
        if(rfbo) {
            glGetFramebufferAttachmentParameteriv(0x8ca8u/*GL_READ_FRAMEBUFFER*/,GL_COLOR_ATTACHMENT0,
                GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,&rtype);
            if(rtype==GL_TEXTURE) {
                glGetFramebufferAttachmentParameteriv(0x8ca8u,GL_COLOR_ATTACHMENT0,
                    GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,&rname);
                if(rname>0 && !sgfx_ui_context_refresh(context,(GLuint)rname))return;
            }
        }
    }
    glBlitFramebuffer(srcX0,srcY0,srcX1,srcY1,dstX0,dstY0,dstX1,dstY1,mask,filter);
    after_draw(context);
}
const GLubyte *sgfx_ui_GetString(void *context,GLenum name)
{
    if(!sgfx_ui_bind(context))return NULL;
    /* Retained20H392 recognizes0x8a1e as its separate private extension list.
     * Santoni implements none of those private extensions. Do not ask Mesa
     * to interpret this enum or consume the caller's existing GL error. */
    if(name==0x8a1e)return (const GLubyte *)"";
    return glGetString(name);
}
GLenum sgfx_ui_GetError(void *context)
{
    sgfx_ui_trace_slot(102,"glGetError");
    if(!sgfx_ui_bind(context))return GL_INVALID_OPERATION;
    GLenum err=glGetError();
    if(err!=GL_NO_ERROR) {
        static unsigned err_seen;
        if(++err_seen<=12) {fprintf(stderr,"UGG EAGL: glGetError #%u -> 0x%x\n",err_seen,(unsigned)err);(void)fflush(stderr);}
    }
    return err;
}
void sgfx_ui_GetIntegerv(void *context,GLenum pname,GLint *out)
{
    sgfx_ui_trace_slot(104,"glGetIntegerv");
    if(!out || !sgfx_ui_bind(context))return;
    if(pname==GL_TEXTURE_BINDING_2D || pname==GL_TEXTURE_BINDING_RECTANGLE) {
        struct sgfx_ui_mesa *m=sgfx_ui_context_backend(context);int u=unit(context);if(!m || u<0)return;
        *out=(GLint)(pname==GL_TEXTURE_BINDING_RECTANGLE?m->texture_rect[u]:m->texture_2d[u]);
    } else glGetIntegerv(pname,out);
}
/* CoreAnimation on iOS 16 invokes these diagnostic/hint APPLE entry points
 * routinely. Treating them as non-fatal no-ops (as in ios-sweet_k6a) avoids
 * permanently poisoning the EAGLSharegroup on the first frame. */
void sgfx_ui_FramebufferParameterivAPPLE(void *context,GLenum target,GLenum pname,const GLint *params)
{(void)target;(void)pname;(void)params;(void)sgfx_ui_bind(context);}
void sgfx_ui_GetFramebufferParameterivAPPLE(void *context,GLenum target,GLenum pname,GLint *params)
{(void)target;(void)pname;if(params)*params=0;(void)sgfx_ui_bind(context);}
void sgfx_ui_LabelObjectWithResponsibleProcessAPPLE(void *context,GLenum object,GLuint name,GLint process)
{(void)object;(void)name;(void)process;(void)sgfx_ui_bind(context);}

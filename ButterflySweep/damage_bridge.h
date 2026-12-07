#ifndef BUTTERFLY_DAMAGE_BRIDGE_H
#define BUTTERFLY_DAMAGE_BRIDGE_H
#include "damage_script.h"

/* LuaManager is the same public managed bridge used by Kibo, invoked only on Game. */
static int damage_bind(Context *c,const CabbirdIl2CppApiV1 *a) {
    if(c->lua_string)return 1;
    if(!a->il2cpp_class_get_type || !a->il2cpp_image_get_name || !a->il2cpp_string_new || !a->il2cpp_string_length ||
       !a->il2cpp_string_chars || !a->il2cpp_array_length || !a->il2cpp_gchandle_new ||
       !a->il2cpp_gchandle_get_target || !a->il2cpp_gchandle_free)return fail(c,"Lua bridge API unavailable");
    size_t count=0;
    const CabbirdIl2CppAssemblyV1 **assemblies=a->il2cpp_domain_get_assemblies(a->il2cpp_domain_get(),&count);
    if(!assemblies || count>4096)return fail(c,"Lua bridge assembly list unavailable");
    Class *manager=NULL;
    for(size_t i=0;i<count;++i) {
        CabbirdIl2CppImageV1 *image=a->il2cpp_assembly_get_image(assemblies[i]);
        const char *name=image?a->il2cpp_image_get_name(image):NULL;
        if(!name || (strcmp(name,"Assembly-CSharp") && strcmp(name,"Assembly-CSharp.dll")))continue;
        Class *k=a->il2cpp_class_from_name(image,"Lens.Framework.Managers","LuaManager");
        if(manager && k && manager!=k)return fail(c,"ambiguous LuaManager");
        if(k)manager=k;
    }
    const char *string_arg[]={"System.String"},*index_arg[]={"System.Int32"};
    const Method *started=method(c,a,manager,"IsLuaStarted","System.Boolean",1,NULL,0);
    const Method *evaluate=method(c,a,manager,"DoString","System.Object[]",1,string_arg,1);
    const Method *array=method(c,a,find_class(a,"System","Array"),"GetValue","System.Object",0,index_arg,1);
    if(!started || !evaluate || !array)return fail(c,"LuaManager method contract unavailable");
    c->lua_started=started;c->lua_array_get=array;c->lua_string=evaluate;return 1;
}
static Object *damage_invoke(Context *c,const CabbirdIl2CppApiV1 *a,const Method *m,Object *self,void **args,int *ok) {
    Object *exception=NULL;++c->managed_calls;
    Object *out=a->il2cpp_runtime_invoke(m,self,args,&exception);
    *ok=exception==NULL;if(!*ok)fail(c,"Lua bridge raised a managed exception");return out;
}
static int damage_eval(Context *c,const CabbirdIl2CppApiV1 *a,const char *script,char *out,size_t cap) {
    if(!damage_bind(c,a))return 0;
    int ok=0;Object *ready=damage_invoke(c,a,c->lua_started,NULL,NULL,&ok);
    unsigned char started=0;void *value=ready?a->il2cpp_object_unbox(ready):NULL;
    if(!ok || !value || !OK(c->core->read_memory(c->core->user,(uintptr_t)value,(CabbirdMutableByteSpanV1){&started,1})) || !started)
        return fail(c,"game Lua runtime not ready");
    Object *text=a->il2cpp_string_new(script);if(!text)return fail(c,"Lua script allocation failed");
    CabbirdIl2CppGCHandleV1 input=a->il2cpp_gchandle_new(text,0);
    if(!input)return fail(c,"Lua script root allocation failed");
    void *args[]={a->il2cpp_gchandle_get_target(input)};
    Object *response=damage_invoke(c,a,c->lua_string,NULL,args,&ok);
    CabbirdIl2CppGCHandleV1 result=ok&&response?a->il2cpp_gchandle_new(response,0):NULL;
    a->il2cpp_gchandle_free(input);
    if(!ok || !result)return fail(c,"Lua evaluation returned no result");
    response=a->il2cpp_gchandle_get_target(result);
    if(!type_is(a,a->il2cpp_class_get_type(a->il2cpp_object_get_class(response)),"System.Object[]") || a->il2cpp_array_length(response)!=1) {
        a->il2cpp_gchandle_free(result);return fail(c,"Lua result must contain one string");
    }
    int32_t index=0;void *indices[]={&index};
    Object *first=damage_invoke(c,a,c->lua_array_get,response,indices,&ok);
    if(!ok || !first || !type_is(a,a->il2cpp_class_get_type(a->il2cpp_object_get_class(first)),"System.String")) {
        a->il2cpp_gchandle_free(result);return fail(c,"Lua result is not a string");
    }
    int32_t length=a->il2cpp_string_length(first);
    const CabbirdIl2CppCharV1 *chars=a->il2cpp_string_chars(first);
    int n=length>0 && length<4096 && chars?WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,(const wchar_t*)chars,length,out,(int)cap-1,NULL,NULL):0;
    if(n>0)out[n]=0;
    a->il2cpp_gchandle_free(result);
    return n>0?1:fail(c,"Lua result string is empty or too long");
}
static int submit_damage(Context *c,const CabbirdIl2CppApiV1 *a,const SweepRow *r,int32_t attacker,double radius) {
    const SweepTarget *target=sweep_target(&c->catalog,r->config_id);
    if(!target)return fail(c,"target species is no longer selected");
    char script[sizeof(butterfly_damage_script)+256],response[512];
    int n=snprintf(script,sizeof(script),"local targetId,configId,poolIndex,targetVersion,actorId,radius=%d,%d,%u,%d,%d,%.6f\nlocal expectedPetId=%d\n%s",
        r->entity_id,r->config_id,r->pool_index,r->version,attacker,radius,target->pet_id,butterfly_damage_script);
    if(n<0 || (size_t)n>=sizeof(script))return fail(c,"damage script exceeded its bound");
    if(!damage_eval(c,a,script,response,sizeof(response)))return 0;
    log_detail(c,"damage-result",response);
    unsigned hits=0;int consumed=0;
    if(sscanf(response,"ok|%u%n",&hits,&consumed)==1 && response[consumed]==0 && hits<=8)return 1;
    return fail(c,response);
}
#endif

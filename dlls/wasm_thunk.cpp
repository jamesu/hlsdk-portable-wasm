#include "extdll.h"
#include "enginecallback.h"
#include "util.h"
#include "edict.h"
#include "cbase.h"
#include "entity_state.h"
#include <stdarg.h>
#include <stdio.h>

template<typename T> const char* simpleNameForFunc(T val)
{
   void* fuck = reinterpret_cast<void*>(&val);
   unsigned int vi = ((unsigned int*)fuck)[0];
   return NAME_FOR_FUNCTION((void*)vi);
}

#ifdef __cplusplus
extern "C" {
#endif

// Helper macro to declare a wasm import from module "engine".
#define ENGINE_IMPORT(ret, sym, ...) \
  __attribute__((import_module("engine"), import_name(#sym))) ret Engine_##sym(__VA_ARGS__)

/* --------------------------
   Engine imports (one per field in enginefuncs_t)
   -------------------------- */

ENGINE_IMPORT(int,               PrecacheModel,                const char* s);
ENGINE_IMPORT(int,               PrecacheSound,                const char* s);
ENGINE_IMPORT(void,              SetModel,                     edict_t* e, const char* m);
ENGINE_IMPORT(int,               ModelIndex,                   const char* m);
ENGINE_IMPORT(int,               ModelFrames,                  int modelIndex);
ENGINE_IMPORT(void,              SetSize,                      edict_t* e, const float* rgflMin, const float* rgflMax);
ENGINE_IMPORT(void,              ChangeLevel,                  const char* s1, const char* s2);
ENGINE_IMPORT(void,              GetSpawnParms,                edict_t* ent);
ENGINE_IMPORT(void,              SaveSpawnParms,               edict_t* ent);
ENGINE_IMPORT(float,             VecToYaw,                     const float* rgflVector);
ENGINE_IMPORT(void,              VecToAngles,                  const float* in, float* out);
ENGINE_IMPORT(void,              MoveToOrigin,                 edict_t* ent, const float* pflGoal, float dist, int iMoveType);
ENGINE_IMPORT(void,              ChangeYaw,                    edict_t* ent);
ENGINE_IMPORT(void,              ChangePitch,                  edict_t* ent);
ENGINE_IMPORT(edict_t*,          FindEntityByString,           edict_t* start, const char* field, const char* value);
ENGINE_IMPORT(int,               GetEntityIllum,               edict_t* e);
ENGINE_IMPORT(edict_t*,          FindEntityInSphere,           edict_t* start, const float* org, float rad);
ENGINE_IMPORT(edict_t*,          FindClientInPVS,              edict_t* e);
ENGINE_IMPORT(edict_t*,          EntitiesInPVS,                edict_t* pplayer);
ENGINE_IMPORT(void,              MakeVectors,                  const float* v);
ENGINE_IMPORT(void,              AngleVectors,                 const float* v, float* fwd, float* right, float* up);
ENGINE_IMPORT(edict_t*,          CreateEntity,                 void);
ENGINE_IMPORT(void,              RemoveEntity,                 edict_t* e);
ENGINE_IMPORT(edict_t*,          CreateNamedEntity,            int className);
ENGINE_IMPORT(void,              MakeStatic,                   edict_t* ent);
ENGINE_IMPORT(int,               EntIsOnFloor,                 edict_t* e);
ENGINE_IMPORT(int,               DropToFloor,                  edict_t* e);
ENGINE_IMPORT(int,               WalkMove,                     edict_t* ent, float yaw, float dist, int iMode);
ENGINE_IMPORT(void,              SetOrigin,                    edict_t* e, const float* org);
ENGINE_IMPORT(void,              EmitSound,                    edict_t* ent, int channel, const char* sample, float volume, float attenuation, int flags, int pitch);
ENGINE_IMPORT(void,              EmitAmbientSound,             edict_t* ent, const float* pos, const char* samp, float vol, float attn, int flags, int pitch);
ENGINE_IMPORT(void,              TraceLine,                    const float* v1, const float* v2, int fNoMonsters, edict_t* skip, TraceResult* tr);
ENGINE_IMPORT(void,              TraceToss,                    edict_t* pent, edict_t* ignore, TraceResult* tr);
ENGINE_IMPORT(int,               TraceMonsterHull,             edict_t* pedict, const float* v1, const float* v2, int fNoMonsters, edict_t* skip, TraceResult* tr);
ENGINE_IMPORT(void,              TraceHull,                    const float* v1, const float* v2, int fNoMonsters, int hull, edict_t* skip, TraceResult* tr);
ENGINE_IMPORT(void,              TraceModel,                   const float* v1, const float* v2, int hull, edict_t* pent, TraceResult* tr);
ENGINE_IMPORT(const char*,       TraceTexture,                 edict_t* pTextureEntity, const float* v1, const float* v2);
ENGINE_IMPORT(void,              TraceSphere,                  const float* v1, const float* v2, int fNoMonsters, float radius, edict_t* skip, TraceResult* tr);
ENGINE_IMPORT(void,              GetAimVector,                 edict_t* ent, float speed, float* out);
ENGINE_IMPORT(void,              ServerCommand,                const char* str);
ENGINE_IMPORT(void,              ServerExecute,                void);
//ENGINE_IMPORT(void,              ClientCommand,                edict_t* ent, const char* fmt, ...);           // varargs
ENGINE_IMPORT(void,              ClientCommandBuffer,          edict_t* ent, const char* buffer);
ENGINE_IMPORT(void,              ParticleEffect,               const float* org, const float* dir, float color, float count);
ENGINE_IMPORT(void,              LightStyle,                   int style, const char* val);
ENGINE_IMPORT(int,               DecalIndex,                   const char* name);
ENGINE_IMPORT(int,               PointContents,                const float* v);
ENGINE_IMPORT(void,              MessageBegin,                 int dest, int type, const float* origin, edict_t* ed);
ENGINE_IMPORT(void,              MessageEnd,                   void);
ENGINE_IMPORT(void,              WriteByte,                    int v);
ENGINE_IMPORT(void,              WriteChar,                    int v);
ENGINE_IMPORT(void,              WriteShort,                   int v);
ENGINE_IMPORT(void,              WriteLong,                    int v);
ENGINE_IMPORT(void,              WriteAngle,                   float v);
ENGINE_IMPORT(void,              WriteCoord,                   float v);
ENGINE_IMPORT(void,              WriteString,                  const char* s);
ENGINE_IMPORT(void,              WriteEntity,                  int v);
ENGINE_IMPORT(void,              CVarRegister,                 cvar_t* c);
ENGINE_IMPORT(float,             CVarGetFloat,                 const char* name);
ENGINE_IMPORT(const char*,       CVarGetString,                const char* name);
ENGINE_IMPORT(void,              CVarSetFloat,                 const char* name, float v);
ENGINE_IMPORT(void,              CVarSetString,                const char* name, const char* v);
//ENGINE_IMPORT(void,              AlertMessage,                 ALERT_TYPE atype, const char* fmt, ...);       // varargs
ENGINE_IMPORT(void,              AlertMessageBuffer,                 int atype, const char* buffer);
//ENGINE_IMPORT(void,              EngineFprintf,                FILE* f, const char* fmt, ...);                // varargs
//ENGINE_IMPORT(void*,             PvAllocEntPrivateData,        edict_t* e, int cb);
//ENGINE_IMPORT(void*,             PvEntPrivateData,             edict_t* e);
//ENGINE_IMPORT(void,              FreeEntPrivateData,           edict_t* e);
ENGINE_IMPORT(const char*,       SzFromIndex,                  int iString);
ENGINE_IMPORT(int,               AllocString,                  const char* v);
//ENGINE_IMPORT(struct entvars_s*, GetVarsOfEnt,                 edict_t* e);
ENGINE_IMPORT(edict_t*,          PEntityOfEntOffset,           int entOfs);
ENGINE_IMPORT(int,               EntOffsetOfPEntity,           const edict_t* e);
ENGINE_IMPORT(int,               IndexOfEdict,                 const edict_t* e);
ENGINE_IMPORT(edict_t*,          PEntityOfEntIndex,            int idx);
ENGINE_IMPORT(edict_t*,          FindEntityByVars,             struct entvars_s* v);
ENGINE_IMPORT(void*,             GetModelPtr,                  edict_t* e);
ENGINE_IMPORT(int,               RegUserMsg,                   const char* name, int size);
ENGINE_IMPORT(void,              AnimationAutomove,            const edict_t* e, float time);
ENGINE_IMPORT(void,              GetBonePosition,              const edict_t* e, int iBone, float* org, float* ang);
//ENGINE_IMPORT(void*,             FunctionFromName,             const char* name);
//ENGINE_IMPORT(const char*,       NameForFunction,              void* fn);
ENGINE_IMPORT(void,              ClientPrintf,                 edict_t* e, PRINT_TYPE ptype, const char* msg);
ENGINE_IMPORT(void,              ServerPrint,                  const char* msg);
ENGINE_IMPORT(const char*,       Cmd_Args,                     void);
ENGINE_IMPORT(const char*,       Cmd_Argv,                     int argc);
ENGINE_IMPORT(int,               Cmd_Argc,                     void);
ENGINE_IMPORT(void,              GetAttachment,                const edict_t* e, int iAttachment, float* org, float* ang);
ENGINE_IMPORT(void,              CRC32_Init,                   CRC32_t* p);
ENGINE_IMPORT(void,              CRC32_ProcessBuffer,          CRC32_t* p, void* buf, int len);
ENGINE_IMPORT(void,              CRC32_ProcessByte,            CRC32_t* p, unsigned char ch);
ENGINE_IMPORT(CRC32_t,           CRC32_Final,                  CRC32_t p);
ENGINE_IMPORT(int,               RandomLong,                   int lLow, int lHigh);
ENGINE_IMPORT(float,             RandomFloat,                  float flLow, float flHigh);
ENGINE_IMPORT(void,              SetView,                      const edict_t* client, const edict_t* viewent);
ENGINE_IMPORT(float,             Time,                         void);
ENGINE_IMPORT(void,              CrosshairAngle,               const edict_t* client, float pitch, float yaw);
ENGINE_IMPORT(byte*,             LoadFileForMe,                const char* filename, int* plen);
ENGINE_IMPORT(void,              FreeFile,                     void* buffer);
ENGINE_IMPORT(void,              EndSection,                   const char* name);
ENGINE_IMPORT(int,               CompareFileTime,              char* f1, char* f2, int* iCompare);
ENGINE_IMPORT(void,              GetGameDir,                   char* out);
ENGINE_IMPORT(void,              Cvar_RegisterVariable,        cvar_t* variable);
ENGINE_IMPORT(void,              FadeClientVolume,             const edict_t* e, int fadePercent, int fadeOutSec, int holdTime, int fadeInSec);
ENGINE_IMPORT(void,              SetClientMaxspeed,            const edict_t* e, float fNewMaxspeed);
ENGINE_IMPORT(edict_t*,          CreateFakeClient,             const char* netname);
ENGINE_IMPORT(void,              RunPlayerMove,                edict_t* fakeclient, const float* viewangles, float fwd, float side, float up, unsigned short buttons, byte impulse, byte msec);
ENGINE_IMPORT(int,               NumberOfEntities,             void);
ENGINE_IMPORT(char*,             GetInfoKeyBuffer,             edict_t* e);
ENGINE_IMPORT(char*,             InfoKeyValue,                 char* infobuffer, const char* key);
ENGINE_IMPORT(void,              SetKeyValue,                  char* infobuffer, const char* key, const char* value);
ENGINE_IMPORT(void,              SetClientKeyValue,            int clientIndex, char* infobuffer, const char* key, const char* value);
ENGINE_IMPORT(int,               IsMapValid,                   const char* filename);
ENGINE_IMPORT(void,              StaticDecal,                  const float* origin, int decalIndex, int entityIndex, int modelIndex);
ENGINE_IMPORT(int,               PrecacheGeneric,              const char* s);
ENGINE_IMPORT(int,               GetPlayerUserId,              edict_t* e);
ENGINE_IMPORT(void,              BuildSoundMsg,                edict_t* entity, int channel, const char* sample, float volume, float attenuation, int fFlags, int pitch, int msg_dest, int msg_type, const float* pOrigin, edict_t* ed);
ENGINE_IMPORT(int,               IsDedicatedServer,            void);
ENGINE_IMPORT(cvar_t*,           CVarGetPointer,               const char* name);
ENGINE_IMPORT(unsigned int,      GetPlayerWONId,               edict_t* e);
ENGINE_IMPORT(void,              Info_RemoveKey,               char* s, const char* key);
ENGINE_IMPORT(const char*,       GetPhysicsKeyValue,           const edict_t* pClient, const char* key);
ENGINE_IMPORT(void,              SetPhysicsKeyValue,           const edict_t* pClient, const char* key, const char* value);
ENGINE_IMPORT(const char*,       GetPhysicsInfoString,         const edict_t* pClient);
ENGINE_IMPORT(unsigned short,    PrecacheEvent,                int type, const char* psz);
ENGINE_IMPORT(void,              PlaybackEvent,                int flags, const edict_t* pInvoker, unsigned short eventindex, float delay, const float* origin, const float* angles, float fparam1, float fparam2, int iparam1, int iparam2, int bparam1, int bparam2);
ENGINE_IMPORT(unsigned char*,    SetFatPVS,                    const float* org);
ENGINE_IMPORT(unsigned char*,    SetFatPAS,                    const float* org);
ENGINE_IMPORT(int,               CheckVisibility,              const edict_t* entity, unsigned char* pset);
ENGINE_IMPORT(void,              DeltaSetField,                struct delta_s* pFields, const char* fieldname);
ENGINE_IMPORT(void,              DeltaUnsetField,              struct delta_s* pFields, const char* fieldname);
ENGINE_IMPORT(void,              DeltaAddEncoder,              const char* name, void (*conditionalencode)(struct delta_s*, const unsigned char*, const unsigned char*));
ENGINE_IMPORT(int,               GetCurrentPlayer,             void);
ENGINE_IMPORT(int,               CanSkipPlayer,                const edict_t* player);
ENGINE_IMPORT(int,               DeltaFindField,               struct delta_s* pFields, const char* fieldname);
ENGINE_IMPORT(void,              DeltaSetFieldByIndex,         struct delta_s* pFields, int fieldNumber);
ENGINE_IMPORT(void,              DeltaUnsetFieldByIndex,       struct delta_s* pFields, int fieldNumber);
ENGINE_IMPORT(void,              SetGroupMask,                 int mask, int op);
ENGINE_IMPORT(int,               CreateInstancedBaseline,      int classname, struct entity_state_s* baseline);
ENGINE_IMPORT(void,              Cvar_DirectSet,               struct cvar_s* var, const char* value);
ENGINE_IMPORT(void,              ForceUnmodified,              FORCE_TYPE type, const float* mins, const float* maxs, const char* filename);
ENGINE_IMPORT(void,              GetPlayerStats,               const edict_t* pClient, int* ping, int* packet_loss);
ENGINE_IMPORT(void,              AddServerCommand,             const char* cmd_name, void (*function)(void));
ENGINE_IMPORT(qboolean,          Voice_GetClientListening,     int iReceiver, int iSender);
ENGINE_IMPORT(qboolean,          Voice_SetClientListening,     int iReceiver, int iSender, qboolean bListen);
ENGINE_IMPORT(const char*,       GetPlayerAuthId,              edict_t* e);
ENGINE_IMPORT(void*,             SequenceGet,                  const char* fileName, const char* entryName);
ENGINE_IMPORT(void*,             SequencePickSentence,         const char* groupName, int pickMethod, int* picked);
ENGINE_IMPORT(int,               GetFileSize,                  const char* filename);
ENGINE_IMPORT(unsigned int,      GetApproxWavePlayLen,         const char* filepath);
ENGINE_IMPORT(int,               IsCareerMatch,                void);
ENGINE_IMPORT(int,               GetLocalizedStringLength,     const char* label);
ENGINE_IMPORT(void,              RegisterTutorMessageShown,    int mid);
ENGINE_IMPORT(int,               GetTimesTutorMessageShown,    int mid);
ENGINE_IMPORT(void,              ProcessTutorMessageDecayBuffer, int* buffer, int bufferLength);
ENGINE_IMPORT(void,              ConstructTutorMessageDecayBuffer, int* buffer, int bufferLength);
ENGINE_IMPORT(void,              ResetTutorMessageDecayData,   void);
ENGINE_IMPORT(void,              QueryClientCvarValue,         const edict_t* player, const char* cvarName);
ENGINE_IMPORT(void,              QueryClientCvarValue2,        const edict_t* player, const char* cvarName, int requestID);
ENGINE_IMPORT(int,               CheckParm,                    char* parm, char** ppnext);
ENGINE_IMPORT(edict_t*,          PEntityOfEntIndexAllEntities, int idx);


static void Mod_AlertMessage(ALERT_TYPE atype, const char* fmt, ...) {
  char buf[2048];
  va_list ap; va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  Engine_AlertMessageBuffer((int)atype, buf);
}

static void Mod_EngineFprintf(FILE* pfile, const char* fmt, ...) {
  (void)pfile; // we don’t shuttle real FILE* across WASM; use a channel id if you like
  char buf[2048];
  va_list ap; va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  // NOTE: should use wasi FILE* here
}

static void Mod_ClientCommand(edict_t* ent, const char* fmt, ...) {
  char buf[1024];
  va_list ap; va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  Engine_ClientCommandBuffer(ent, buf);
}

static void* Mod_PvAllocEntPrivateData(edict_t* e, int cb)
{
    if (!e || cb <= 0)
    {
        return nullptr;
    }

    void* pv = malloc(cb);
    if (pv)
    {
        memset(pv, 0, cb);
    }

    e->pvPrivateData = pv;
    return pv;
}

static void* Mod_PvEntPrivateData(edict_t* e)
{
    return e ? e->pvPrivateData : nullptr;
}

static void Mod_FreeEntPrivateData(edict_t* e)
{
    if (e && e->pvPrivateData) 
    {
        free(e->pvPrivateData);
        e->pvPrivateData = nullptr;
    }
}

static void* Mod_FunctionFromName(const char* func)
{
   for (auto* itr = FuncWrapper<BASEPTR>::head(); itr; itr = itr->m_next)
   {
      if (strcmp(func, itr->m_name) == 0)
      {
         return itr->ptr();
      }
   }

   for (auto* itr = FuncWrapper<ENTITYFUNCPTR>::head(); itr; itr = itr->m_next)
   {
      if (strcmp(func, itr->m_name) == 0)
      {
         return itr->ptr();
      }
   }

   for (auto* itr = FuncWrapper<USEPTR>::head(); itr; itr = itr->m_next)
   {
      if (strcmp(func, itr->m_name) == 0)
      {

         g_engfuncs.pfnServerPrint(itr->m_name);
         return itr->ptr();
      }
   }

   return NULL;
}

static const char* Mod_NameForFunction(void* fn)
{
   for (auto* itr = FuncWrapper<BASEPTR>::head(); itr; itr = itr->m_next)
   {
      void* fuck = reinterpret_cast<void*>(&itr->m_funcPtr);
      unsigned int vi = ((unsigned int*)fuck)[0];
      if (reinterpret_cast<void*>(vi) == fn)
      {
         return itr->m_name;
      }
   }

   for (auto* itr = FuncWrapper<ENTITYFUNCPTR>::head(); itr; itr = itr->m_next)
   {
      void* fuck = reinterpret_cast<void*>(&itr->m_funcPtr);
      unsigned int vi = ((unsigned int*)fuck)[0];
      if (reinterpret_cast<void*>(vi) == fn)
      {
         return itr->m_name;
      }
   }

   for (auto* itr = FuncWrapper<USEPTR>::head(); itr; itr = itr->m_next)
   {
      void* fuck = reinterpret_cast<void*>(&itr->m_funcPtr);
      unsigned int vi = ((unsigned int*)fuck)[0];
      if (reinterpret_cast<void*>(&itr->m_funcPtr) == fn)
      {
         return itr->m_name;
      }
   }

   return NULL;
}

static struct entvars_s* Mod_GetVarsOfEnt(edict_t* e)
{
   return e ? &e->v : NULL;
}

#ifdef __cplusplus
} // extern "C"
#endif

// --------- Initializer to fill enginefuncs_t from the imports ---------

static inline void EngineImports_Init(enginefuncs_t* eng)
{
    // Defensive: require a valid pointer
    if (!eng) return;

    eng->pfnPrecacheModel = Engine_PrecacheModel;
    eng->pfnPrecacheSound = Engine_PrecacheSound;
    eng->pfnSetModel = Engine_SetModel;
    eng->pfnModelIndex = Engine_ModelIndex;
    eng->pfnModelFrames = Engine_ModelFrames;
    eng->pfnSetSize = Engine_SetSize;
    eng->pfnChangeLevel = Engine_ChangeLevel;
    eng->pfnGetSpawnParms = Engine_GetSpawnParms;
    eng->pfnSaveSpawnParms = Engine_SaveSpawnParms;
    eng->pfnVecToYaw = Engine_VecToYaw;
    eng->pfnVecToAngles = Engine_VecToAngles;
    eng->pfnMoveToOrigin = Engine_MoveToOrigin;
    eng->pfnChangeYaw = Engine_ChangeYaw;
    eng->pfnChangePitch = Engine_ChangePitch;
    eng->pfnFindEntityByString = Engine_FindEntityByString;
    eng->pfnGetEntityIllum = Engine_GetEntityIllum;
    eng->pfnFindEntityInSphere = Engine_FindEntityInSphere;
    eng->pfnFindClientInPVS = Engine_FindClientInPVS;
    eng->pfnEntitiesInPVS = Engine_EntitiesInPVS;
    eng->pfnMakeVectors = Engine_MakeVectors;
    eng->pfnAngleVectors = Engine_AngleVectors;
    eng->pfnCreateEntity = Engine_CreateEntity;
    eng->pfnRemoveEntity = Engine_RemoveEntity;
    eng->pfnCreateNamedEntity = Engine_CreateNamedEntity;
    eng->pfnMakeStatic = Engine_MakeStatic;
    eng->pfnEntIsOnFloor = Engine_EntIsOnFloor;
    eng->pfnDropToFloor = Engine_DropToFloor;
    eng->pfnWalkMove = Engine_WalkMove;
    eng->pfnSetOrigin = Engine_SetOrigin;
    eng->pfnEmitSound = Engine_EmitSound;
    eng->pfnEmitAmbientSound = Engine_EmitAmbientSound;
    eng->pfnTraceLine = Engine_TraceLine;
    eng->pfnTraceToss = Engine_TraceToss;
    eng->pfnTraceMonsterHull = Engine_TraceMonsterHull;
    eng->pfnTraceHull = Engine_TraceHull;
    eng->pfnTraceModel = Engine_TraceModel;
    eng->pfnTraceTexture = Engine_TraceTexture;
    eng->pfnTraceSphere = Engine_TraceSphere;
    eng->pfnGetAimVector = Engine_GetAimVector;
    eng->pfnServerCommand = Engine_ServerCommand;
    eng->pfnServerExecute = Engine_ServerExecute;
    eng->pfnClientCommand = Mod_ClientCommand;           // varargs
    eng->pfnParticleEffect = Engine_ParticleEffect;
    eng->pfnLightStyle = Engine_LightStyle;
    eng->pfnDecalIndex = Engine_DecalIndex;
    eng->pfnPointContents = Engine_PointContents;
    eng->pfnMessageBegin = Engine_MessageBegin;
    eng->pfnMessageEnd = Engine_MessageEnd;
    eng->pfnWriteByte = Engine_WriteByte;
    eng->pfnWriteChar = Engine_WriteChar;
    eng->pfnWriteShort = Engine_WriteShort;
    eng->pfnWriteLong = Engine_WriteLong;
    eng->pfnWriteAngle = Engine_WriteAngle;
    eng->pfnWriteCoord = Engine_WriteCoord;
    eng->pfnWriteString = Engine_WriteString;
    eng->pfnWriteEntity = Engine_WriteEntity;
    eng->pfnCVarRegister = Engine_CVarRegister;
    eng->pfnCVarGetFloat = Engine_CVarGetFloat;
    eng->pfnCVarGetString = Engine_CVarGetString;
    eng->pfnCVarSetFloat = Engine_CVarSetFloat;
    eng->pfnCVarSetString = Engine_CVarSetString;
    eng->pfnAlertMessage = Mod_AlertMessage;             // varargs
    eng->pfnEngineFprintf = Mod_EngineFprintf;           // varargs
    eng->pfnPvAllocEntPrivateData = Mod_PvAllocEntPrivateData;
    eng->pfnPvEntPrivateData = Mod_PvEntPrivateData;
    eng->pfnFreeEntPrivateData = Mod_FreeEntPrivateData;
    eng->pfnSzFromIndex = Engine_SzFromIndex;
    eng->pfnAllocString = Engine_AllocString;
    eng->pfnGetVarsOfEnt = Mod_GetVarsOfEnt;
    eng->pfnPEntityOfEntOffset = Engine_PEntityOfEntOffset;
    eng->pfnEntOffsetOfPEntity = Engine_EntOffsetOfPEntity;
    eng->pfnIndexOfEdict = Engine_IndexOfEdict;
    eng->pfnPEntityOfEntIndex = Engine_PEntityOfEntIndex;
    eng->pfnFindEntityByVars = Engine_FindEntityByVars;
    eng->pfnGetModelPtr = Engine_GetModelPtr;
    eng->pfnRegUserMsg = Engine_RegUserMsg;
    eng->pfnAnimationAutomove = Engine_AnimationAutomove;
    eng->pfnGetBonePosition = Engine_GetBonePosition;
    eng->pfnFunctionFromName = Mod_FunctionFromName;
    eng->pfnNameForFunction = Mod_NameForFunction;
    eng->pfnClientPrintf = Engine_ClientPrintf;
    eng->pfnServerPrint = Engine_ServerPrint;
    eng->pfnCmd_Args = Engine_Cmd_Args;
    eng->pfnCmd_Argv = Engine_Cmd_Argv;
    eng->pfnCmd_Argc = Engine_Cmd_Argc;
    eng->pfnGetAttachment = Engine_GetAttachment;
    eng->pfnCRC32_Init = Engine_CRC32_Init;
    eng->pfnCRC32_ProcessBuffer = Engine_CRC32_ProcessBuffer;
    eng->pfnCRC32_ProcessByte = Engine_CRC32_ProcessByte;
    eng->pfnCRC32_Final = Engine_CRC32_Final;
    eng->pfnRandomLong = Engine_RandomLong;
    eng->pfnRandomFloat = Engine_RandomFloat;
    eng->pfnSetView = Engine_SetView;
    eng->pfnTime = Engine_Time;
    eng->pfnCrosshairAngle = Engine_CrosshairAngle;
    eng->pfnLoadFileForMe = Engine_LoadFileForMe;
    eng->pfnFreeFile = Engine_FreeFile;
    eng->pfnEndSection = Engine_EndSection;
    eng->pfnCompareFileTime = Engine_CompareFileTime;
    eng->pfnGetGameDir = Engine_GetGameDir;
    eng->pfnCvar_RegisterVariable = Engine_Cvar_RegisterVariable;
    eng->pfnFadeClientVolume = Engine_FadeClientVolume;
    eng->pfnSetClientMaxspeed = Engine_SetClientMaxspeed;
    eng->pfnCreateFakeClient = Engine_CreateFakeClient;
    eng->pfnRunPlayerMove = Engine_RunPlayerMove;
    eng->pfnNumberOfEntities = Engine_NumberOfEntities;
    eng->pfnGetInfoKeyBuffer = Engine_GetInfoKeyBuffer;
    eng->pfnInfoKeyValue = Engine_InfoKeyValue;
    eng->pfnSetKeyValue = Engine_SetKeyValue;
    eng->pfnSetClientKeyValue = Engine_SetClientKeyValue;
    eng->pfnIsMapValid = Engine_IsMapValid;
    eng->pfnStaticDecal = Engine_StaticDecal;
    eng->pfnPrecacheGeneric = Engine_PrecacheGeneric;
    eng->pfnGetPlayerUserId = Engine_GetPlayerUserId;
    eng->pfnBuildSoundMsg = Engine_BuildSoundMsg;
    eng->pfnIsDedicatedServer = Engine_IsDedicatedServer;
    eng->pfnCVarGetPointer = Engine_CVarGetPointer;
    eng->pfnGetPlayerWONId = Engine_GetPlayerWONId;
    eng->pfnInfo_RemoveKey = Engine_Info_RemoveKey;
    eng->pfnGetPhysicsKeyValue = Engine_GetPhysicsKeyValue;
    eng->pfnSetPhysicsKeyValue = Engine_SetPhysicsKeyValue;
    eng->pfnGetPhysicsInfoString = Engine_GetPhysicsInfoString;
    eng->pfnPrecacheEvent = Engine_PrecacheEvent;
    eng->pfnPlaybackEvent = Engine_PlaybackEvent;
    eng->pfnSetFatPVS = Engine_SetFatPVS;
    eng->pfnSetFatPAS = Engine_SetFatPAS;
    eng->pfnCheckVisibility = Engine_CheckVisibility;
    eng->pfnDeltaSetField = Engine_DeltaSetField;
    eng->pfnDeltaUnsetField = Engine_DeltaUnsetField;
    eng->pfnDeltaAddEncoder = Engine_DeltaAddEncoder;
    eng->pfnGetCurrentPlayer = Engine_GetCurrentPlayer;
    eng->pfnCanSkipPlayer = Engine_CanSkipPlayer;
    eng->pfnDeltaFindField = Engine_DeltaFindField;
    eng->pfnDeltaSetFieldByIndex = Engine_DeltaSetFieldByIndex;
    eng->pfnDeltaUnsetFieldByIndex = Engine_DeltaUnsetFieldByIndex;
    eng->pfnSetGroupMask = Engine_SetGroupMask;
    eng->pfnCreateInstancedBaseline = Engine_CreateInstancedBaseline;
    eng->pfnCvar_DirectSet = Engine_Cvar_DirectSet;
    eng->pfnForceUnmodified = Engine_ForceUnmodified;
    eng->pfnGetPlayerStats = Engine_GetPlayerStats;
    eng->pfnAddServerCommand = Engine_AddServerCommand;
    eng->pfnVoice_GetClientListening = Engine_Voice_GetClientListening;
    eng->pfnVoice_SetClientListening = Engine_Voice_SetClientListening;
    eng->pfnGetPlayerAuthId = Engine_GetPlayerAuthId;
    eng->pfnSequenceGet = Engine_SequenceGet;
    eng->pfnSequencePickSentence = Engine_SequencePickSentence;
    eng->pfnGetFileSize = Engine_GetFileSize;
    eng->pfnGetApproxWavePlayLen = Engine_GetApproxWavePlayLen;
    eng->pfnIsCareerMatch = Engine_IsCareerMatch;
    eng->pfnGetLocalizedStringLength = Engine_GetLocalizedStringLength;
    eng->pfnRegisterTutorMessageShown = Engine_RegisterTutorMessageShown;
    eng->pfnGetTimesTutorMessageShown = Engine_GetTimesTutorMessageShown;
    eng->pfnProcessTutorMessageDecayBuffer = Engine_ProcessTutorMessageDecayBuffer;
    eng->pfnConstructTutorMessageDecayBuffer = Engine_ConstructTutorMessageDecayBuffer;
    eng->pfnResetTutorMessageDecayData = Engine_ResetTutorMessageDecayData;
    eng->pfnQueryClientCvarValue = Engine_QueryClientCvarValue;
    eng->pfnQueryClientCvarValue2 = Engine_QueryClientCvarValue2;
    eng->CheckParm = Engine_CheckParm;
    eng->pfnPEntityOfEntIndexAllEntities = Engine_PEntityOfEntIndexAllEntities;
}


#ifdef __cplusplus
extern "C" {
#endif



DLL_C_EXPORT
void HL_InitEngineFuncsAndVars(globalvars_t* globalsPtr)
{
   EngineImports_Init(&g_engfuncs);
   gpGlobals = globalsPtr;
}

DLL_C_EXPORT
void* HL_Alloc(uint32_t size)
{
    void* p = malloc(size);
    memset(p,'\0',size);
    return p;
}

DLL_C_EXPORT
void HL_Free(void* ptr)
{
    if (ptr) 
   {
      free(ptr);
   }
}

DLL_C_EXPORT
int HL_SpawnThunk(const char* className, entvars_t* pev)
{
   if (className) 
   {
      for (auto* itr = SpawnWrapper::head(); itr; itr = itr->m_next)
      {
         if (strcmp(className, itr->m_name) == 0)
         {
            itr->m_funcPtr(pev);
            return 1;
         }
      }
   }
   return 0;
}

DLL_C_EXPORT
void HL_EnumerateFuncPtrs()
{
   char buf[256];

   g_engfuncs.pfnServerPrint("BASEPTR");
   for (auto* itr = FuncWrapper<BASEPTR>::head(); itr; itr = itr->m_next)
   {
      void* fuck = reinterpret_cast<void*>(&itr->m_funcPtr);
      snprintf(buf, 256, "   %s=%p,%p", itr->m_name, ((unsigned int*)fuck)[0], ((unsigned int*)fuck)[1]);
      g_engfuncs.pfnServerPrint(buf);
   }

   g_engfuncs.pfnServerPrint("ENTITYFUNCPTR");
   for (auto* itr = FuncWrapper<ENTITYFUNCPTR>::head(); itr; itr = itr->m_next)
   {
      void* fuck = reinterpret_cast<void*>(&itr->m_funcPtr);
      snprintf(buf, 256, "   %s=%p,%p", itr->m_name, ((unsigned int*)fuck)[0], ((unsigned int*)fuck)[1]);
      g_engfuncs.pfnServerPrint(buf);
   }

   g_engfuncs.pfnServerPrint("USEPTR");
   for (auto* itr = FuncWrapper<USEPTR>::head(); itr; itr = itr->m_next)
   {
      void* fuck = reinterpret_cast<void*>(&itr->m_funcPtr);
      snprintf(buf, 256, "   %s=%p,%p", itr->m_name, ((unsigned int*)fuck)[0], ((unsigned int*)fuck)[1]);
      g_engfuncs.pfnServerPrint(buf);
   }
}

extern cvar_t weaponstay;

DLL_C_EXPORT
void HL_TestCVars()
{
   char buf[256];
   // DEBUG CVars
   snprintf(buf, 256, "mp_weaponstay=%g(%s)", weaponstay.value, weaponstay.string);
   g_engfuncs.pfnServerPrint(buf);
}


// New DLL Funcs

DLL_C_EXPORT
void OnFreeEntPrivateData(edict_t *pEnt)
{
}

DLL_C_EXPORT
void GameShutdown(void)
{

}

DLL_C_EXPORT
int ShouldCollide(edict_t *pentTouched, edict_t *pentOther )
{
   return 0;
}

DLL_C_EXPORT
void CvarValue(const edict_t *pEnt, const char *value)
{

}

DLL_C_EXPORT
void CvarValue2(const edict_t *pEnt, int requestID, const char *cvarName, const char *value)
{

}

// Safe STRING() for NULL_STRING / 0
static const char* STR(string_t s) 
{
    return (s != 0) ? STRING(s) : "<null>";
}

// g_engfuncs.pfnServerPrint with printf-style formatting
static void ServerPrintF(const char* fmt, ...) 
{
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    g_engfuncs.pfnServerPrint(buf);
}

static void PrintVec3Label(const char* label, const float v[3]) 
{
    ServerPrintF("    %s=(%g %g %g)", label, v[0], v[1], v[2]);
}

// --- Core dumpers ----------------------------------------------------------

static void DumpEntvars(const entvars_t* v) 
{
    // string_t
    ServerPrintF("    classname=\"%s\"", STR(v->classname));
    ServerPrintF("    globalname=\"%s\"", STR(v->globalname));

    // vec3_t blocks
    PrintVec3Label("origin", v->origin);
    PrintVec3Label("oldorigin", v->oldorigin);
    PrintVec3Label("velocity", v->velocity);
    PrintVec3Label("basevelocity", v->basevelocity);
    PrintVec3Label("clbasevelocity", v->clbasevelocity);
    PrintVec3Label("movedir", v->movedir);

    PrintVec3Label("angles", v->angles);
    PrintVec3Label("avelocity", v->avelocity);
    PrintVec3Label("punchangle", v->punchangle);
    PrintVec3Label("v_angle", v->v_angle);

    // parametric
    PrintVec3Label("endpos", v->endpos);
    PrintVec3Label("startpos", v->startpos);
    ServerPrintF("    impacttime=%g", v->impacttime);
    ServerPrintF("    starttime=%g", v->starttime);

    // view locking
    ServerPrintF("    fixangle=%d", v->fixangle);
    ServerPrintF("    idealpitch=%g", v->idealpitch);
    ServerPrintF("    pitch_speed=%g", v->pitch_speed);
    ServerPrintF("    ideal_yaw=%g", v->ideal_yaw);
    ServerPrintF("    yaw_speed=%g", v->yaw_speed);

    // modelindex
    ServerPrintF("    modelindex=%d", v->modelindex);

    // model + view/weapon models
    ServerPrintF("    model=\"%s\"", STR(v->model));
    ServerPrintF("    viewmodel=%d", v->viewmodel);
    ServerPrintF("    weaponmodel=%d", v->weaponmodel);

    // bounds
    PrintVec3Label("absmin", v->absmin);
    PrintVec3Label("absmax", v->absmax);
    PrintVec3Label("mins", v->mins);
    PrintVec3Label("maxs", v->maxs);
    PrintVec3Label("size", v->size);

    // timing
    ServerPrintF("    ltime=%g", v->ltime);
    ServerPrintF("    nextthink=%g", v->nextthink);

    // movement/solid
    ServerPrintF("    movetype=%d", v->movetype);
    ServerPrintF("    solid=%d", v->solid);

    // skin/body/effects/phys
    ServerPrintF("    skin=%d", v->skin);
    ServerPrintF("    body=%d", v->body);
    ServerPrintF("    effects=%d", v->effects);
    ServerPrintF("    gravity=%g", v->gravity);
    ServerPrintF("    friction=%g", v->friction);

    // lighting
    ServerPrintF("    light_level=%d", v->light_level);

    // animation
    ServerPrintF("    sequence=%d", v->sequence);
    ServerPrintF("    gaitsequence=%d", v->gaitsequence);
    ServerPrintF("    frame=%g", v->frame);
    ServerPrintF("    animtime=%g", v->animtime);
    ServerPrintF("    framerate=%g", v->framerate);
    ServerPrintF("    controller[4]=%u,%u,%u,%u",
                 (unsigned)v->controller[0], (unsigned)v->controller[1],
                 (unsigned)v->controller[2], (unsigned)v->controller[3]);
    ServerPrintF("    blending[2]=%u,%u",
                 (unsigned)v->blending[0], (unsigned)v->blending[1]);

    // render
    ServerPrintF("    scale=%g", v->scale);
    ServerPrintF("    rendermode=%d", v->rendermode);
    ServerPrintF("    renderamt=%g", v->renderamt);
    PrintVec3Label("rendercolor", v->rendercolor);
    ServerPrintF("    renderfx=%d", v->renderfx);

    // gameplay
    ServerPrintF("    health=%g", v->health);
    ServerPrintF("    frags=%g", v->frags);
    ServerPrintF("    weapons=%d", v->weapons);
    ServerPrintF("    takedamage=%g", v->takedamage);

    // flags/viewofs
    ServerPrintF("    deadflag=%d", v->deadflag);
    PrintVec3Label("view_ofs", v->view_ofs);

    // input
    ServerPrintF("    button=%d", v->button);
    ServerPrintF("    impulse=%d", v->impulse);

    // edict pointers
    ServerPrintF("    chain=%p", (void*)v->chain);
    ServerPrintF("    dmg_inflictor=%p", (void*)v->dmg_inflictor);
    ServerPrintF("    enemy=%p", (void*)v->enemy);
    ServerPrintF("    aiment=%p", (void*)v->aiment);
    ServerPrintF("    owner=%p", (void*)v->owner);
    ServerPrintF("    groundentity=%p", (void*)v->groundentity);

    // flags
    ServerPrintF("    spawnflags=%d", v->spawnflags);
    ServerPrintF("    flags=%d", v->flags);

    // team/color/water
    ServerPrintF("    colormap=%d", v->colormap);
    ServerPrintF("    team=%d", v->team);

    ServerPrintF("    max_health=%g", v->max_health);
    ServerPrintF("    teleport_time=%g", v->teleport_time);
    ServerPrintF("    armortype=%g", v->armortype);
    ServerPrintF("    armorvalue=%g", v->armorvalue);
    ServerPrintF("    waterlevel=%d", v->waterlevel);
    ServerPrintF("    watertype=%d", v->watertype);

    // targets / names / messages
    ServerPrintF("    target=\"%s\"", STR(v->target));
    ServerPrintF("    targetname=\"%s\"", STR(v->targetname));
    ServerPrintF("    netname=\"%s\"", STR(v->netname));
    ServerPrintF("    message=\"%s\"", STR(v->message));

    // damage bookkeeping
    ServerPrintF("    dmg_take=%g", v->dmg_take);
    ServerPrintF("    dmg_save=%g", v->dmg_save);
    ServerPrintF("    dmg=%g", v->dmg);
    ServerPrintF("    dmgtime=%g", v->dmgtime);

    // noises
    ServerPrintF("    noise=\"%s\"", STR(v->noise));
    ServerPrintF("    noise1=\"%s\"", STR(v->noise1));
    ServerPrintF("    noise2=\"%s\"", STR(v->noise2));
    ServerPrintF("    noise3=\"%s\"", STR(v->noise3));

    // timers/speed
    ServerPrintF("    speed=%g", v->speed);
    ServerPrintF("    air_finished=%g", v->air_finished);
    ServerPrintF("    pain_finished=%g", v->pain_finished);
    ServerPrintF("    radsuit_finished=%g", v->radsuit_finished);

    // container
    ServerPrintF("    pContainingEntity=%p", (void*)v->pContainingEntity);

    // misc player
    ServerPrintF("    playerclass=%d", v->playerclass);
    ServerPrintF("    maxspeed=%g", v->maxspeed);

    ServerPrintF("    fov=%g", v->fov);
    ServerPrintF("    weaponanim=%d", v->weaponanim);

    ServerPrintF("    pushmsec=%d", v->pushmsec);

    // movement state
    ServerPrintF("    bInDuck=%d", v->bInDuck);
    ServerPrintF("    flTimeStepSound=%d", v->flTimeStepSound);
    ServerPrintF("    flSwimTime=%d", v->flSwimTime);
    ServerPrintF("    flDuckTime=%d", v->flDuckTime);
    ServerPrintF("    iStepLeft=%d", v->iStepLeft);
    ServerPrintF("    flFallVelocity=%g", v->flFallVelocity);

    // game state
    ServerPrintF("    gamestate=%d", v->gamestate);

    // input history
    ServerPrintF("    oldbuttons=%d", v->oldbuttons);

    // group
    ServerPrintF("    groupinfo=%d", v->groupinfo);

    // mod user fields
    ServerPrintF("    iuser1=%d", v->iuser1);
    ServerPrintF("    iuser2=%d", v->iuser2);
    ServerPrintF("    iuser3=%d", v->iuser3);
    ServerPrintF("    iuser4=%d", v->iuser4);

    ServerPrintF("    fuser1=%g", v->fuser1);
    ServerPrintF("    fuser2=%g", v->fuser2);
    ServerPrintF("    fuser3=%g", v->fuser3);
    ServerPrintF("    fuser4=%g", v->fuser4);

    PrintVec3Label("vuser1", v->vuser1);
    PrintVec3Label("vuser2", v->vuser2);
    PrintVec3Label("vuser3", v->vuser3);
    PrintVec3Label("vuser4", v->vuser4);

    ServerPrintF("    euser1=%p", (void*)v->euser1);
    ServerPrintF("    euser2=%p", (void*)v->euser2);
    ServerPrintF("    euser3=%p", (void*)v->euser3);
    ServerPrintF("    euser4=%p", (void*)v->euser4);
}

static void DumpEdictHeader(const edict_t* ed, int index) {
    ServerPrintF("edict #%d @%p", index, (const void*)ed);
    ServerPrintF("  free=%d  serialnumber=%d  headnode=%d  num_leafs=%d  freetime=%g  pvPrivateData=%p",
                 ed->free, ed->serialnumber, ed->headnode, ed->num_leafs, ed->freetime, ed->pvPrivateData);
}

DLL_C_EXPORT
void DumpEdict(const edict_t* ed, int index) {
    if (!ed) return;
    DumpEdictHeader(ed, index);
    DumpEntvars(const_cast<entvars_t*>(&ed->v));

    if (ed->pvPrivateData)
    {
      CBaseEntity* ent = static_cast<CBaseEntity*>(ed->pvPrivateData);
      char buf[256];
      snprintf(buf, 256, "think=%s,touch=%s,use=%s,blocked=%s", simpleNameForFunc(ent->m_pfnThink), simpleNameForFunc(ent->m_pfnTouch), simpleNameForFunc(ent->m_pfnUse), simpleNameForFunc(ent->m_pfnBlocked));
      g_engfuncs.pfnServerPrint(buf);
    }
}

DLL_C_EXPORT
void DumpAllEdicts(void) {
    if (!gpGlobals) {
        g_engfuncs.pfnServerPrint("gpGlobals is null; cannot dump edicts.\n");
        return;
    }

    ServerPrintF("==== Dumping entities (maxEntities=%d, time=%g) ====\n",
                 gpGlobals->maxEntities, gpGlobals->time);

    const int max = gpGlobals->maxEntities;
    for (int i = 0; i < max; ++i) {
        edict_t* ed = INDEXENT(i);
        if (!ed || ed->free) continue;

        DumpEdict(ed, i);
    }

    g_engfuncs.pfnServerPrint("==== End of edict dump ====\n");
}




#ifdef __cplusplus
} // extern "C"
#endif



// avoid __wasi_fd_write being imported; its not needed
extern "C" __attribute__((used))
__wasi_errno_t __wasi_fd_write(
    __wasi_fd_t fd,

    /**
     * List of scatter/gather vectors from which to retrieve data.
     */
    const __wasi_ciovec_t *iovs,

    /**
     * The length of the array pointed to by `iovs`.
     */
    size_t iovs_len,

    /**
     * The number of bytes written.
     */
    __wasi_size_t *nwritten
) {
  return 0; // __WASI_ERRNO_SUCCESS
}


__wasi_errno_t __wasi_fd_read(
    __wasi_fd_t fd,

    /**
     * List of scatter/gather vectors to which to store data.
     */
    const __wasi_iovec_t *iovs,

    /**
     * The length of the array pointed to by `iovs`.
     */
    size_t iovs_len,

    /**
     * The number of bytes read.
     */
    __wasi_size_t *nread
) {
  return 0;
}

__wasi_errno_t __wasi_fd_seek(
    __wasi_fd_t fd,

    /**
     * The number of bytes to move.
     */
    __wasi_filedelta_t offset,

    /**
     * The base from which the offset is relative.
     */
    __wasi_whence_t whence,

    /**
     * The new offset of the file descriptor, relative to the start of the file.
     */
    __wasi_filesize_t *newoffset
)
{
  return 0;
}


__wasi_errno_t __wasi_fd_close(
    __wasi_fd_t fd
)
{
  return 0;
}















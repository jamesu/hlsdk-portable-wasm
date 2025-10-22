/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
#pragma once
#if !defined(CLIENT_H)
#define CLIENT_H

extern void respawn( entvars_t *pev, BOOL fCopyCorpse );
DLL_C_EXPORT BOOL ClientConnect( edict_t *pEntity, const char *pszName, const char *pszAddress, char szRejectReason[ 128 ] );
DLL_C_EXPORT void ClientDisconnect( edict_t *pEntity );
DLL_C_EXPORT void ClientKill( edict_t *pEntity );
DLL_C_EXPORT void ClientPutInServer( edict_t *pEntity );
DLL_C_EXPORT void ClientCommand( edict_t *pEntity );
DLL_C_EXPORT void ClientUserInfoChanged( edict_t *pEntity, char *infobuffer );
DLL_C_EXPORT void ServerActivate( edict_t *pEdictList, int edictCount, int clientMax );
DLL_C_EXPORT void ServerDeactivate( void );
DLL_C_EXPORT void StartFrame( void );
DLL_C_EXPORT void PlayerPostThink( edict_t *pEntity );
DLL_C_EXPORT void PlayerPreThink( edict_t *pEntity );
DLL_C_EXPORT void ParmsNewLevel( void );
DLL_C_EXPORT void ParmsChangeLevel( void );

extern void ClientPrecache( void );

DLL_C_EXPORT const char *GetGameDescription( void );
DLL_C_EXPORT void PlayerCustomization( edict_t *pEntity, customization_t *pCust );

DLL_C_EXPORT void SpectatorConnect( edict_t *pEntity );
DLL_C_EXPORT void SpectatorDisconnect( edict_t *pEntity );
DLL_C_EXPORT void SpectatorThink( edict_t *pEntity );

DLL_C_EXPORT void Sys_Error( const char *error_string );

DLL_C_EXPORT void SetupVisibility( edict_t *pViewEntity, edict_t *pClient, unsigned char **pvs, unsigned char **pas );
DLL_C_EXPORT void UpdateClientData( const struct edict_s *ent, int sendweapons, struct clientdata_s *cd );
DLL_C_EXPORT int AddToFullPack( struct entity_state_s *state, int e, edict_t *ent, edict_t *host, int hostflags, int player, unsigned char *pSet );
DLL_C_EXPORT void CreateBaseline( int player, int eindex, struct entity_state_s *baseline, struct edict_s *entity, int playermodelindex, vec3_t player_mins, vec3_t player_maxs );
DLL_C_EXPORT void RegisterEncoders( void );

DLL_C_EXPORT int GetWeaponData( struct edict_s *player, struct weapon_data_s *info );

DLL_C_EXPORT void CmdStart( const edict_t *player, const struct usercmd_s *cmd, unsigned int random_seed );
DLL_C_EXPORT void CmdEnd ( const edict_t *player );

DLL_C_EXPORT int ConnectionlessPacket( const struct netadr_s *net_from, const char *args, char *response_buffer, int *response_buffer_size );

DLL_C_EXPORT int GetHullBounds( int hullnumber, float *mins, float *maxs );

DLL_C_EXPORT void CreateInstancedBaselines( void );

DLL_C_EXPORT int InconsistentFile( const edict_t *player, const char *filename, char *disconnect_message );

DLL_C_EXPORT int AllowLagCompensation( void );
#endif // CLIENT_H

/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/


#include "Framework.h"
#include "Action.h"
#include "Bitmap.h"
#include "PicButton.h"
#include "YesNoMessageBox.h"
#include "keydefs.h"
#include "MenuStrings.h"
#include "PlayerIntroduceDialog.h"
#include "gameinfo.h"
#include "AnimatedBanner.h"
#include "MovieBanner.h"
#include <ctype.h>
#include <string.h>

#define ART_MINIMIZE_N	"gfx/shell/min_n"
#define ART_MINIMIZE_F	"gfx/shell/min_f"
#define ART_MINIMIZE_D	"gfx/shell/min_d"
#define ART_CLOSEBTN_N	"gfx/shell/cls_n"
#define ART_CLOSEBTN_F	"gfx/shell/cls_f"
#define ART_CLOSEBTN_D	"gfx/shell/cls_d"

// BLACKLINE: the official server that Play Online joins. The first word of official_server.txt
// in the game folder (address:port) replaces the built-in address, so the server can move
// without a new menu build.
#define OFFICIAL_SERVER_FILE	"official_server.txt"
#define OFFICIAL_SERVER_DEFAULT	""	// the address ships in OFFICIAL_SERVER_FILE, never in the code

class CMenuMain: public CMenuFramework
{
public:
	CMenuMain() : CMenuFramework( "CMenuMain" ) { }

	bool KeyDown( int key ) override;

	void QuitDialogCb();
	void PlayOnlineCb();	// BLACKLINE: join the official server (also console: menu_playonline)
	void UpdateDialogCb();	// BLACKLINE: offer the newer version found by bl_update_check

private:
	void _Init() override;
	void _VidInit( ) override;
	void Think() override;

	void VidInit(bool connected);

	void DisconnectCb();
	void DisconnectDialogCb();
	void HazardCourseDialogCb();
	void HazardCourseCb();

	CMenuAnimatedBanner animatedBanner;
	CMenuMovieBanner movieBanner;

	CMenuPicButton	console;
	CMenuPicButton	resumeGame;
	CMenuPicButton	disconnect;
	CMenuPicButton	newGame;
	CMenuPicButton	hazardCourse;
	CMenuPicButton	configuration;
	CMenuPicButton	saveRestore;
	CMenuPicButton	worldMap;  // CZ:DS
	CMenuPicButton	playOnline;	// BLACKLINE: join the official server
	CMenuPicButton	practice;	// BLACKLINE: a match against AI bots
	CMenuPicButton	update;		// BLACKLINE: shown once bl_update_check has found a newer version
	CMenuAction	versionLabel;	// BLACKLINE: installed version, bottom left
	CMenuPicButton	multiPlayer;
	CMenuPicButton	customGame;
	CMenuPicButton	quit;

	// buttons on top right. Maybe should be drawn if fullscreen == 1?
	CMenuBitmap	minimizeBtn;
	CMenuBitmap	quitButton;

	// quit dialog
	CMenuYesNoMessageBox dialog;

	// BLACKLINE: update dialog and the texts made from the bl_version / bl_update_version cvars
	CMenuYesNoMessageBox updateDialog;
	char szVersion[32];
	char szUpdateName[48];
	char szUpdateMsg[192];
	bool bUpdateFound;

	bool bTrainMap;
	bool bCustomGame;

	// visibility of singleplayer-related buttons
	bool bShowNewGame;
	bool bShowHazardCourse;
	bool bShowSaveRestore;
};

void CMenuMain::QuitDialogCb()
{
	if( CL_IsActive() && EngFuncs::GetCvarFloat( "host_serverstate" ) && EngFuncs::GetCvarFloat( "maxplayers" ) == 1.0f )
		dialog.SetMessage( L( "StringsList_235" ) );
	else
		dialog.SetMessage( L( "Are you sure you want to quit?" ) );

	dialog.onPositive.SetCommand( false, "quit \"menu dialog\"\n" );
	dialog.Show();
}

/*
=================
CMenuMain::PlayOnlineCb

BLACKLINE: connect to the official server
=================
*/
void CMenuMain::PlayOnlineCb()
{
	char addr[128];
	Q_strncpy( addr, OFFICIAL_SERVER_DEFAULT, sizeof( addr ));

	char *afile = (char *)EngFuncs::COM_LoadFile( OFFICIAL_SERVER_FILE, NULL );
	if( afile )
	{
		char token[128];
		if( EngFuncs::COM_ParseFile( afile, token, sizeof( token )) && token[0] )
		{
			// an address only: letters, digits and . : - [ ] (nothing that could start another command)
			bool ok = true;
			for( const char *p = token; *p; p++ )
			{
				if( !isalnum( (unsigned char)*p ) && !strchr( ".:-[]", *p ))
				{
					ok = false;
					break;
				}
			}
			if( ok )
				Q_strncpy( addr, token, sizeof( addr ));
			else
				Con_Printf( "Play Online: bad address in %s\n", OFFICIAL_SERVER_FILE );
		}
		EngFuncs::COM_FreeFile( afile );
	}

	if( !addr[0] )
	{
		Con_Printf( "Play Online: no server address in %s\n", OFFICIAL_SERVER_FILE );
		return;
	}

	EngFuncs::ClientCmdF( false, "connect \"%s\"\n", addr );
	UI_ConnectionProgress_Connect( "" );
}

/*
=================
CMenuMain::UpdateDialogCb

BLACKLINE: bl_update_install starts Update.bat and closes the game
=================
*/
void CMenuMain::UpdateDialogCb()
{
	updateDialog.SetMessage( szUpdateMsg );
	updateDialog.SetPositiveButton( L( "Update" ), PC_UPDATE );
	updateDialog.SetNegativeButton( L( "Later" ), PC_CANCEL );
	updateDialog.onPositive.SetCommand( false, "bl_update_install\n" );
	updateDialog.Show();
}

void CMenuMain::DisconnectCb()
{
	EngFuncs::ClientCmd( false, "disconnect\n" );
	VidInit( false );
	CalcPosition();
	CalcSizes();
	VidInitItems();
}

void CMenuMain::DisconnectDialogCb()
{
	dialog.onPositive = VoidCb( &CMenuMain::DisconnectCb );
	dialog.SetMessage( L( "Really disconnect?" ) );
	dialog.Show();
}

void CMenuMain::HazardCourseDialogCb()
{
	dialog.onPositive = VoidCb( &CMenuMain::HazardCourseCb );;
	dialog.SetMessage( L( "StringsList_234" ) );
	dialog.Show();
}

/*
=================
CMenuMain::Key
=================
*/
bool CMenuMain::KeyDown( int key )
{
	if( UI::Key::IsEscape( key ) )
	{
		if ( CL_IsActive( ))
		{
			if( !dialog.IsVisible() )
				UI_CloseMenu();
		}
		else
		{
			QuitDialogCb( );
		}
		return true;
	}
	return CMenuFramework::KeyDown( key );
}

/*
=================
UI_Main_HazardCourse
=================
*/
void CMenuMain::HazardCourseCb()
{
	UI_PrepareSingleplayerGame( 1 );

	EngFuncs::ClientCmd( false, "hazardcourse\n" );
}

void CMenuMain::_Init( void )
{
	if( gMenu.m_gameinfo.trainmap[0] && stricmp( gMenu.m_gameinfo.trainmap, gMenu.m_gameinfo.startmap ) != 0 )
		bTrainMap = true;
	else bTrainMap = false;

	// BLACKLINE: a standalone game, so no "Change game" page (it listed the engine's base
	// folder as another game)
	bCustomGame = false;

	// console
	console.SetNameAndStatus( L( "GameUI_Console" ), L( "Show console" ) );
	console.iFlags |= QMF_NOTIFY;
	console.SetPicture( PC_CONSOLE );
	console.SetVisibility( gpGlobals->developer );
	SET_EVENT_MULTI( console.onReleased,
	{
		UI_SetActiveMenu( false );
		EngFuncs::KEY_SetDest( KEY_CONSOLE );
	});

	resumeGame.SetNameAndStatus( L( "GameUI_GameMenu_ResumeGame" ), L( "StringsList_188" ) );
	resumeGame.SetPicture( PC_RESUME_GAME );
	resumeGame.iFlags |= QMF_NOTIFY;
	resumeGame.onReleased = UI_CloseMenu;

	disconnect.SetNameAndStatus( L( "GameUI_GameMenu_Disconnect" ), L( "Disconnect from server" ) );
	disconnect.SetPicture( PC_DISCONNECT );
	disconnect.iFlags |= QMF_NOTIFY;
	disconnect.onReleased = VoidCb( &CMenuMain::DisconnectDialogCb );

	newGame.SetNameAndStatus( L( "GameUI_NewGame" ), L( "StringsList_189" ) );
	newGame.SetPicture( PC_NEW_GAME );
	newGame.iFlags |= QMF_NOTIFY;
	newGame.onReleased = UI_NewGame_Menu;

	hazardCourse.SetNameAndStatus( L( "GameUI_TrainingRoom" ), L( "StringsList_190" ) );
	hazardCourse.SetPicture( PC_HAZARD_COURSE );
	hazardCourse.iFlags |= QMF_NOTIFY;
	hazardCourse.onReleasedClActive = VoidCb( &CMenuMain::HazardCourseDialogCb );
	hazardCourse.onReleased = VoidCb( &CMenuMain::HazardCourseCb );

	playOnline.SetNameAndStatus( L( "Play Online" ), L( "Join the official BLACKLINE server" ) );
	playOnline.SetPicture( PC_MULTIPLAYER );
	playOnline.iFlags |= QMF_NOTIFY;
	playOnline.onReleased = VoidCb( &CMenuMain::PlayOnlineCb );

	practice.SetNameAndStatus( L( "Practice" ), L( "Play a match against AI bots" ) );
	practice.SetPicture( PC_NEW_GAME );
	practice.iFlags |= QMF_NOTIFY;
	practice.onReleased = UI_Practice_Menu;

	// BLACKLINE: the update button stays hidden until Think sees a newer version
	bUpdateFound = false;
	szUpdateName[0] = szUpdateMsg[0] = 0;
	update.SetNameAndStatus( szUpdateName, L( "Download and install the new version" ) );
	update.SetPicture( PC_UPDATE );
	update.iFlags |= QMF_NOTIFY;
	update.onReleased = VoidCb( &CMenuMain::UpdateDialogCb );

	const char *ver = EngFuncs::GetCvarString( "bl_version" );
	if( ver[0] ) snprintf( szVersion, sizeof( szVersion ), "v%s", ver );
	else szVersion[0] = 0;
	versionLabel.szName = szVersion;
	versionLabel.iFlags = QMF_INACTIVE | QMF_DROPSHADOW;
	versionLabel.colorBase = uiColorHelp;
	versionLabel.SetCharSize( QM_SMALLFONT );

	multiPlayer.SetNameAndStatus( L( "GameUI_Multiplayer" ), L( "StringsList_198" ) );
	multiPlayer.SetPicture( PC_MULTIPLAYER );
	multiPlayer.iFlags |= QMF_NOTIFY;
	multiPlayer.onReleased = UI_MultiPlayer_Menu;

	configuration.SetNameAndStatus( L( "GameUI_Options" ), L( "StringsList_193" ) );
	configuration.SetPicture( PC_CONFIG );
	configuration.iFlags |= QMF_NOTIFY;
	configuration.onReleased = UI_Options_Menu;

	saveRestore.iFlags |= QMF_NOTIFY;

	if( UI_IsCZDS( ))
	{
		worldMap.SetNameAndStatus( L_GAME( "CZERO_WorldMap" ), L( "Choose a mission" ) );
		worldMap.iFlags |= QMF_NOTIFY;
		worldMap.onReleased = UI_WorldMap_Menu;
	}

	customGame.SetNameAndStatus( L( "GameUI_ChangeGame" ), L( "StringsList_530" ) );
	customGame.SetPicture( PC_CUSTOM_GAME );
	customGame.iFlags |= QMF_NOTIFY;
	customGame.onReleased = UI_CustomGame_Menu;

	// BLACKLINE: no "Previews" button (it advertised Valve's product lineup)

	quit.SetNameAndStatus( L( "GameUI_GameMenu_Quit" ), L( "StringsList_196" ) ); // "Quit playing <game title>"
	quit.SetPicture( PC_QUIT );
	quit.iFlags |= QMF_NOTIFY;
	quit.onReleased = VoidCb( &CMenuMain::QuitDialogCb );

	quitButton.SetPicture( ART_CLOSEBTN_N, ART_CLOSEBTN_F, ART_CLOSEBTN_D );
	quitButton.iFlags = QMF_MOUSEONLY;
	quitButton.eFocusAnimation = QM_HIGHLIGHTIFFOCUS;
	quitButton.onReleased = VoidCb( &CMenuMain::QuitDialogCb );

	minimizeBtn.SetPicture( ART_MINIMIZE_N, ART_MINIMIZE_F, ART_MINIMIZE_D );
	minimizeBtn.iFlags = QMF_MOUSEONLY;
	minimizeBtn.eFocusAnimation = QM_HIGHLIGHTIFFOCUS;
	minimizeBtn.onReleased.SetCommand( false, "minimize\n" );

	const bool mpOnly = gMenu.m_gameinfo.gamemode == GAME_MULTIPLAYER_ONLY;
	const bool hasStartMap = gMenu.m_gameinfo.startmap[0] != 0;

	// singleplayer-related buttons are not added to the menu at all
	// when they can't be used, so they don't take any space
	bShowNewGame = !mpOnly && hasStartMap;

	// Counter-Strike may define a training map despite being marked as GAME_MULTIPLAYER_ONLY
	bShowHazardCourse = bTrainMap;
	bShowSaveRestore = !mpOnly || bTrainMap;

	if ( gMenu.m_gameinfo.gamemode == GAME_SINGLEPLAYER_ONLY )
		multiPlayer.SetGrayed( true );

	// server.dll needs for reading savefiles or startup newgame
	if( !EngFuncs::CheckGameDll( ))
	{
		saveRestore.SetGrayed( true );
		hazardCourse.SetGrayed( true );
		newGame.SetGrayed( true );
	}

	if( FBitSet( gMenu.m_gameinfo.flags, GFL_ANIMATED_TITLE ))
	{
		if( !uiStatic.lowmemory && animatedBanner.TryLoad())
			AddItem( animatedBanner );
	}
	else
	{
		AddItem( movieBanner );
	}

	dialog.Link( this );
	updateDialog.Link( this );

	AddItem( banner );
	AddItem( console );
	AddItem( disconnect );
	AddItem( resumeGame );

	if ( bShowNewGame )
		AddItem( newGame );

	if( UI_IsCZDS( ))
		AddItem( worldMap );

	if ( bShowHazardCourse )
		AddItem( hazardCourse );

	AddItem( configuration );

	if ( bShowSaveRestore )
		AddItem( saveRestore );

	AddItem( update );
	AddItem( playOnline );
	AddItem( practice );
	AddItem( multiPlayer );

	if ( bCustomGame )
		AddItem( customGame );

	AddItem( quit );
	AddItem( versionLabel );
	AddItem( minimizeBtn );
	AddItem( quitButton );
}

/*
=================
UI_Main_Init
=================
*/
void CMenuMain::VidInit( bool connected )
{
	int hoffset = ( 70 / 640.0 ) * 1024.0;

	// in original menu Previews is located at specific point
	int previews_voffset = ( 404 / 480.0 ) * 768.0;

	// no visible console button gap
	int ygap = (( 404 - 373 ) / 480.0 ) * 768.0;

	// statically positioned items
	minimizeBtn.SetRect( uiStatic.width - 72, 13, 32, 32 );
	quitButton.SetRect( uiStatic.width - 36, 13, 32, 32 );

	// Quit keeps its original slot; the rest move down one row into the old Previews slot
	quit.SetCoord( hoffset, previews_voffset + ygap );

	// let's start calculating positions
	int yoffset = previews_voffset;

	if( bCustomGame )
	{
		customGame.SetCoord( hoffset, yoffset );
		yoffset -= ygap;
	}

	multiPlayer.SetCoord( hoffset, yoffset );
	yoffset -= ygap;

	practice.SetCoord( hoffset, yoffset );
	yoffset -= ygap;

	// Play Online: only while not in a game (Resume game and Disconnect take its place then)
	if( !connected )
	{
		playOnline.SetCoord( hoffset, yoffset );
		yoffset -= ygap;

		// the update button sits right above it, and only while not in a game either
		if( bUpdateFound )
		{
			update.SetCoord( hoffset, yoffset );
			yoffset -= ygap;
		}
	}

	versionLabel.SetCoord( hoffset, previews_voffset + ygap * 2 );

	bool single = gpGlobals->maxClients < 2;

	if( bShowSaveRestore )
	{
		saveRestore.SetCoord( hoffset, yoffset );
		yoffset -= ygap;
	}

	configuration.SetCoord( hoffset, yoffset );
	yoffset -= ygap;

	if( bShowHazardCourse )
	{
		hazardCourse.SetCoord( hoffset, yoffset );
		yoffset -= ygap;
	}

	if( UI_IsCZDS( ))
	{
		worldMap.SetCoord( hoffset, yoffset );
		yoffset -= ygap;
	}

	if( bShowNewGame )
	{
		newGame.SetCoord( hoffset, yoffset );
		yoffset -= ygap;
	}

	if( connected )
	{
		resumeGame.SetCoord( hoffset, yoffset );
		yoffset -= ygap;

		if( !single )
		{
			disconnect.SetCoord( hoffset, yoffset );
			yoffset -= ygap;
		}
	}

	console.SetCoord( hoffset, yoffset );
	yoffset -= ygap;

	// now figure out what's visible
	playOnline.SetVisibility( !connected );
	update.SetVisibility( bUpdateFound && !connected );
	resumeGame.SetVisibility( connected );
	disconnect.SetVisibility( connected && !single );

	if( connected && single )
	{
		saveRestore.SetNameAndStatus( L( "Save\\Load Game" ), L( "StringsList_192" ) );
		saveRestore.SetPicture( PC_SAVE_LOAD_GAME );
		saveRestore.onReleased = UI_SaveLoad_Menu;
	}
	else
	{
		saveRestore.SetNameAndStatus( L( "GameUI_LoadGame" ), L( "StringsList_191" ) );
		saveRestore.SetPicture( PC_LOAD_GAME );
		saveRestore.onReleased = UI_LoadGame_Menu;
	}
}

void CMenuMain::_VidInit()
{
	VidInit( CL_IsActive() );
}

void CMenuMain::Think()
{
	if( gpGlobals->developer )
	{
		if( !console.IsVisible( ))
			console.Show();
	}
	else
	{
		if( console.IsVisible( ))
			console.Hide();
	}

	// BLACKLINE: ask the release page once per session, then wait for the engine's answer
	static bool asked = false;
	if( !asked )
	{
		asked = true;
		EngFuncs::ClientCmd( false, "bl_update_check\n" );
	}

	if( !bUpdateFound )
	{
		const char *newver = EngFuncs::GetCvarString( "bl_update_version" );
		if( newver[0] )
		{
			bUpdateFound = true;
			snprintf( szUpdateName, sizeof( szUpdateName ), "Update to v%s", newver );
			snprintf( szUpdateMsg, sizeof( szUpdateMsg ),
				"BLACKLINE v%s is available.\nThe game closes, updates itself\nand starts again.", newver );
			update.SetNameAndStatus( szUpdateName, L( "Download and install the new version" ) );

			// lay the buttons out again, as after a disconnect
			VidInit( CL_IsActive( ));
			CalcPosition();
			CalcSizes();
			VidInitItems();
		}
	}

	CMenuFramework::Think();
}

ADD_MENU( menu_main, CMenuMain, UI_Main_Menu );

// BLACKLINE: joins the official server, as the Play Online button does (bindable)
static void UI_PlayOnline_f( void )
{
	menu_main->PlayOnlineCb();
}
ADD_COMMAND( menu_playonline, UI_PlayOnline_f );

/*
=================
UI_QuitDialog_f

called by the engine when the OS asks to quit (window close button, Cmd+Q on macOS...)
=================
*/
static void UI_QuitDialog_f( void )
{
	// nothing to lose, quit immediately
	if( !CL_IsActive( ))
	{
		EngFuncs::ClientCmd( false, "quit \"menu\"\n" );
		return;
	}

	if( !UI_IsVisible( ))
		UI_Main_Menu();

	menu_main->QuitDialogCb();
}
ADD_COMMAND( menu_quit, UI_QuitDialog_f );

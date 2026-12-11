/*
Practice.cpp - BLACKLINE: a local match against AI bots in one click

Starts a listen server like Create server does, with its Game options (time limit,
kill limit, health regen, killstreaks), and fills both teams with AI bots:
"N vs N" keeps N players a side (bl_bot_quota 2N, you included).
The choices are kept in ui_practice_* cvars (registered in UI_Init, saved in config.cfg).
*/

#include "Framework.h"
#include "PicButton.h"
#include "SpinControl.h"
#include "Action.h"
#include "YesNoMessageBox.h"
#include "PlayerIntroduceDialog.h"
#include "StringArrayModel.h"
#include "StringVectorModel.h"

#define ART_BANNER	"gfx/shell/head_practice"

static const char *s_modes[] = { "Team Deathmatch", "Search & Destroy" };
static const char *s_sizes[] = { "1 vs 1", "2 vs 2", "3 vs 3", "4 vs 4", "5 vs 5", "6 vs 6" };
static const char *s_skills[] = { "Easy", "Normal", "Hard", "Expert" };

class CMenuPractice : public CMenuFramework
{
public:
	CMenuPractice() : CMenuFramework( "CMenuPractice" ),
		modeModel( s_modes, ARRAYSIZE( s_modes )),
		sizeModel( s_sizes, ARRAYSIZE( s_sizes )),
		skillModel( s_skills, ARRAYSIZE( s_skills )) { }

	void Show() override;
	void StartFromCvars();	// console: menu_practice_start

private:
	void SyncFromCvars();
	void _Init() override;
	void _VidInit() override;
	void LoadMaps();
	void Begin();

	CMenuSpinControl map, mode, size, skill;
	CStringVectorModel mapTitles;	// shown: "Random", then each map's title
	CUtlVector<CUtlString> mapNames;	// same order: "", then bl_...
	CStringArrayModel modeModel, sizeModel, skillModel;

	CMenuAction hint[3];
	CMenuYesNoMessageBox msgBox;
	CMenuPicButton *start;
};

void CMenuPractice::LoadMaps()
{
	mapTitles.RemoveAll();
	mapNames.RemoveAll();
	mapTitles.AddToTail( CUtlString( L( "GameUI_RandomMap" )));
	mapNames.AddToTail( CUtlString( "" ));

	char *afile;
	if( !EngFuncs::CreateMapsList( true ) || ( afile = (char *)EngFuncs::COM_LoadFile( "maps.lst", NULL )) == NULL )
	{
		Con_Printf( "Practice: can't open maps.lst\n" );
		return;
	}

	char *pfile = afile;
	char name[1024], title[1024];
	while(( pfile = EngFuncs::COM_ParseFile( pfile, name, sizeof( name ))) != NULL )
	{
		if(( pfile = EngFuncs::COM_ParseFile( pfile, title, sizeof( title ))) == NULL )
			Q_strncpy( title, name, sizeof( title ));
		if( !stricmp( name, "bl_test" ))
			continue;	// the developer test range, not a battleground
		mapNames.AddToTail( CUtlString( name ));
		mapTitles.AddToTail( CUtlString( title[0] ? title : name ));
		if( !pfile )
			break;
	}
	EngFuncs::COM_FreeFile( afile );
}

void CMenuPractice::Begin()
{
	if( mapNames.Count() < 2 )
		return;	// no maps

	int idx = (int)map.GetCurrentValue();
	if( idx < 1 || idx >= mapNames.Count() )
		idx = 0;
	EngFuncs::CvarSetString( "ui_practice_map", mapNames[idx].String() );
	if( idx == 0 )
		idx = EngFuncs::RandomLong( 1, mapNames.Count() - 1 );
	const char *mapName = mapNames[idx].String();
	if( !EngFuncs::IsMapValid( mapName ))
		return;

	mode.WriteCvar();
	size.WriteCvar();
	skill.WriteCvar();

	int sd = (int)mode.GetCurrentValue() == 1 ? 1 : 0;
	int perTeam = (int)size.GetCurrentValue() + 1;
	if( perTeam < 1 ) perTeam = 1;
	if( perTeam > (int)ARRAYSIZE( s_sizes )) perTeam = ARRAYSIZE( s_sizes );
	int players = 2 * perTeam;
	int difficulty = (int)skill.GetCurrentValue();
	if( difficulty < 0 ) difficulty = 0;
	if( difficulty > 3 ) difficulty = 3;

	if( EngFuncs::GetCvarFloat( "host_serverstate" ))
	{
		if( EngFuncs::GetCvarFloat( "maxplayers" ) == 1.0f )
			EngFuncs::HostEndGame( "end of the game" );
		else
			EngFuncs::HostEndGame( "starting new server" );
	}

	// the Create server Game options (time and kill limits, regen, killstreaks), then ours on top
	EngFuncs::CvarSetValue( "deathmatch", 1.0f );
	UI_ApplyServerSettings();

	EngFuncs::PlayBackgroundTrack( NULL, NULL );

	char cmd[1024];
	snprintf( cmd, sizeof( cmd ), "exec %s\n", EngFuncs::GetCvarString( "lservercfgfile" ));
	EngFuncs::ClientCmd( true, cmd );

	// as Create server: wait for the old server to shut down, then set maxplayers and start the map
	char escaped[256];
	Com_EscapeCommand( escaped, mapName, sizeof( escaped ));
	snprintf( cmd, sizeof( cmd ),
		"disconnect;menu_connectionprogress localserver;wait;wait;wait;"
		"bl_mode %d;bl_bot_quota %d;bl_bot_difficulty %d;maxplayers %d;latch;map %s\n",
		sd, players, difficulty, players, escaped );
	EngFuncs::ClientCmd( false, cmd );
}

void CMenuPractice::_Init()
{
	banner.SetPicture( ART_BANNER );

	LoadMaps();

	map.SetNameAndStatus( L( "GameUI_Map" ), NULL );
	map.Setup( &mapTitles );
	map.bWrapAround = true;

	mode.SetNameAndStatus( L( "Game mode" ), NULL );
	mode.Setup( &modeModel );
	mode.LinkCvar( "ui_practice_mode", CMenuEditable::CVAR_VALUE );
	mode.bWrapAround = true;

	size.SetNameAndStatus( L( "Team size (you and AI bots)" ), NULL );
	size.Setup( &sizeModel );
	size.LinkCvar( "ui_practice_size", CMenuEditable::CVAR_VALUE );

	skill.SetNameAndStatus( L( "AI bot difficulty" ), NULL );
	skill.Setup( &skillModel );
	skill.LinkCvar( "ui_practice_skill", CMenuEditable::CVAR_VALUE );

	hint[0].szName = L( "AI bots fill both teams, yours included." );
	hint[1].szName = L( "A bot kill earns half the XP of a player kill." );
	hint[2].szName = L( "Time and kill limits: Multiplayer > Create server > Adv. Options." );
	for( int i = 0; i < 3; i++ )
	{
		hint[i].iFlags = QMF_INACTIVE | QMF_DROPSHADOW;
		hint[i].colorBase = uiColorHelp;
		hint[i].SetCharSize( QM_SMALLFONT );
	}

	msgBox.SetMessage( L( "Starting a new game will exit any current game, OK to exit?" ) );
	msgBox.onPositive = VoidCb( &CMenuPractice::Begin );
	msgBox.Link( this );

	AddItem( banner );
	start = AddButton( L( "Start" ), L( "Start a match against AI bots" ), PC_OK, VoidCb( &CMenuPractice::Begin ));
	start->onReleasedClActive = msgBox.MakeOpenEvent();
	start->SetGrayed( mapNames.Count() < 2 );
	AddButton( L( "GameUI_Cancel" ), NULL, PC_CANCEL, VoidCb( &CMenuPractice::Hide ));

	AddItem( map );
	AddItem( mode );
	AddItem( size );
	AddItem( skill );
	for( int i = 0; i < 3; i++ )
		AddItem( hint[i] );
}

void CMenuPractice::_VidInit()
{
	// left of x 520: on 4:3 screens the background's logo starts there
	map.SetRect( 200, 260, 320, 32 );
	mode.SetRect( 200, 350, 320, 32 );
	size.SetRect( 200, 440, 320, 32 );
	skill.SetRect( 200, 530, 320, 32 );
	for( int i = 0; i < 3; i++ )
		hint[i].SetRect( 200, 600 + 28 * i, 760, 24 );	// below the logo
}

void CMenuPractice::SyncFromCvars()
{
	Init();	// the map list is read once, in _Init

	mode.UpdateCvar( true );
	size.UpdateCvar( true );
	skill.UpdateCvar( true );

	// the map is kept by name (a title could change)
	const char *last = EngFuncs::GetCvarString( "ui_practice_map" );
	int idx = 0;
	for( int i = 1; i < mapNames.Count(); i++ )
	{
		if( !stricmp( mapNames[i].String(), last ))
			idx = i;
	}
	map.SetCurrentValue( (float)idx );
}

void CMenuPractice::Show()
{
	SyncFromCvars();
	CMenuFramework::Show();

	// the name you first play under is registered to your profile: ask for it
	// before the first game, like the Multiplayer page does
	if( !UI::Names::CheckIsNameValid( EngFuncs::GetCvarString( "name" )))
		UI_PlayerIntroduceDialog_Show( this );
}

void CMenuPractice::StartFromCvars()
{
	SyncFromCvars();
	Begin();
}

ADD_MENU( menu_practice, CMenuPractice, UI_Practice_Menu );

// starts a match with the last Practice choices (ui_practice_*): bindable, and used by the test scripts
static void UI_Practice_Start( void )
{
	menu_practice->StartFromCvars();
}
ADD_COMMAND( menu_practice_start, UI_Practice_Start );

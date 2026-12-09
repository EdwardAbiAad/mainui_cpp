/*
Framework.cpp -- base menu fullscreen root window
Copyright (C) 2017 a1batross

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/
#include "Framework.h"
#include "PicButton.h"

// menu banners used fiexed rectangle (virtual screenspace at 640x480)
#define UI_BANNER_POSX		72
#define UI_BANNER_POSY		72
#define UI_BANNER_WIDTH		736
#define UI_BANNER_HEIGHT		128

CMenuFramework::CMenuFramework( const char *name ) : BaseClass( name )
{
	memset( m_apBtns, 0, sizeof( m_apBtns ) );
	m_iBtnsNum = 0;
	bannerAnimDirection = ANIM_NO;
}

CMenuFramework::~CMenuFramework()
{
	for( int i = 0; i < m_iBtnsNum; i++ )
	{
		RemoveItem( *( m_apBtns[i] ) );
		delete m_apBtns[i];
		m_apBtns[i] = NULL;
	}
}

void CMenuFramework::Show()
{
	BaseClass::Show();
}

void CMenuFramework::Draw()
{
	static int statusFadeTime;
	static CMenuBaseItem *lastItem;
	CMenuBaseItem *item;

	BaseClass::Draw();

	item = ItemAtCursor();
	// a1ba: maybe this should be somewhere else?
	if( item != lastItem )
	{
		if( item ) item->m_iLastFocusTime = uiStatic.realTime;
		statusFadeTime = uiStatic.realTime;

		lastItem = item;
	}

	// draw status text if status text isn't rendered at right side of an item
	// ideally, framework shouldn't even know about this but since everything
	// WON-styled goes here, let's leave it here...
	if( item && item == lastItem && !FBitSet( item->iFlags, QMF_NOTIFY ) && item->szStatusText != NULL )
	{
		float alpha = bound( 0, ((( uiStatic.realTime - statusFadeTime ) - 100 ) * 0.01f ), 1 );
		int r, g, b, x, len;

		EngFuncs::ConsoleStringLen( item->szStatusText, &len, NULL );

		UnpackRGB( r, g, b, uiColorHelp );
		EngFuncs::DrawSetTextColor( r, g, b, alpha * 255 );
		x = ( ScreenWidth - len ) * 0.5f; // centering

		EngFuncs::DrawConsoleString( x, uiStatic.yOffset + 720 * uiStatic.scaleY, item->szStatusText );
	}
	else statusFadeTime = uiStatic.realTime;
}

void CMenuFramework::Hide()
{
	BaseClass::Hide();
}

void CMenuFramework::Init()
{
	BaseClass::Init();
	pos.x = uiStatic.xOffset;
	pos.y = uiStatic.yOffset;
	size.w = uiStatic.width;
	size.h = 768;
}

void CMenuFramework::VidInit()
{
	pos.x = uiStatic.xOffset;
	pos.y = uiStatic.yOffset;
	size.w = uiStatic.width;
	size.h = 768;
	BaseClass::VidInit();
}

CMenuPicButton * CMenuFramework::AddButton(const char *szName, const char *szStatus, EDefaultBtns buttonPicId, CEventCallback onReleased, int iFlags)
{
	if( m_iBtnsNum >= MAX_FRAMEWORK_PICBUTTONS )
	{
		Host_Error( "Too many pic buttons in framework!" );
		return NULL;
	}

	CMenuPicButton *btn = new CMenuPicButton();

	btn->SetNameAndStatus( szName, szStatus );
	btn->SetPicture( buttonPicId );
	btn->iFlags |= iFlags;
	btn->onReleased = onReleased;
	btn->SetCoord( 72, 230 + m_iBtnsNum * 50 );
	AddItem( btn );

	m_apBtns[m_iBtnsNum++] = btn;

	return btn;
}

CMenuPicButton * CMenuFramework::AddButton( const char *szName, const char *szStatus, const char *szButtonPath, CEventCallback onReleased, int iFlags, int hotkey )
{
	if( m_iBtnsNum >= MAX_FRAMEWORK_PICBUTTONS )
	{
		Host_Error( "Too many pic buttons in framework!" );
		return NULL;
	}

	CMenuPicButton *btn = new CMenuPicButton();

	btn->SetNameAndStatus( szName, szStatus );
	btn->SetPicture( szButtonPath, hotkey );
	btn->iFlags |= iFlags;
	btn->onReleased = onReleased;
	btn->SetCoord( 72, 230 + m_iBtnsNum * 50 );
	AddItem( btn );

	m_apBtns[m_iBtnsNum++] = btn;

	return btn;
}

void CMenuFramework::RealignButtons( void )
{
	for( int i = 0, j = 0; i < m_iBtnsNum; i++ )
	{
		if( !m_apBtns[i]->IsVisible())
			continue;

		m_apBtns[i]->SetCoord( 72, 230 + j * 50 );
		m_apBtns[i]->CalcPosition();
		j++;
	}
}

bool CMenuFramework::KeyDown( int key )
{
	bool b = BaseClass::KeyDown( key );

	if( UI::Key::IsEscape( key ))
	{
		const CMenuBaseWindow *newWindow = WindowStack()->Current();

		if( newWindow != nullptr && newWindow != this && newWindow->IsRoot() )
		{
			PrepareBannerAnimation( ANIM_CLOSING, nullptr );
		}
	}

	return b;
}

void CMenuFramework::PrepareBannerAnimation( EAnimation direction, CMenuPicButton *initiator )
{
	// banner is not present, ignore
	if( banner.Parent() != this )
		return;

	bannerAnimDirection = direction;
	if( initiator )
	{
		bannerRects[0].pt = initiator->GetRenderPosition();
		bannerRects[0].sz = initiator->GetRenderSize();

		bannerRects[1].pt = banner.GetRenderPosition();
		bannerRects[1].sz = banner.GetRenderSize();

		banner.szName = initiator->szName;
	}
}

bool CMenuFramework::DrawAnimation()
{
	bool b = CMenuBaseWindow::DrawAnimation( );

	if( bannerAnimDirection != ANIM_NO )
	{
		float frac;

		if( bannerAnimDirection == ANIM_OPENING )
			frac = ( uiStatic.realTime - m_iTransitionStartTime ) / TTT_PERIOD;
		else
			frac = 1.0f - ( uiStatic.realTime - m_iTransitionStartTime ) / TTT_PERIOD;
		Rect r = Rect::Lerp( bannerRects[0], bannerRects[1], frac );

		banner.Draw( r.pt, r.sz );
	}

	if( b )
		bannerAnimDirection = ANIM_NO;

	return b;
}

CMenuFramework::CMenuBannerBitmap::CMenuBannerBitmap()
{
	// decoration, must not take keyboard focus
	SetBits( iFlags, QMF_INACTIVE );
	SetRect( UI_BANNER_POSX, UI_BANNER_POSY, UI_BANNER_WIDTH, UI_BANNER_HEIGHT );
	SetCharSize( QM_BIGFONT ); // BLACKLINE: matches hTitle*Blur used for text titles
}

// BLACKLINE: titles for text-mode banners, so a menu shows its title even when it was not
// opened by clicking a button (a click copies that button's label over it, see
// PrepareBannerAnimation). Keys match the labels of the buttons that open each menu.
static const char *UI_BannerTitle( const char *pic )
{
	static const struct { const char *pic, *title; } titles[] =
	{
		{ "head_advanced",      "Adv. Controls" },
		{ "head_advoptions",    "Adv. Options" },
		{ "head_audio",         "GameUI_Audio" },
		{ "head_config",        "GameUI_Options" },
		{ "head_controls",      "Controls" },
		{ "head_creategame",    "GameUI_GameMenu_CreateServer" },
		{ "head_custom",        "GameUI_ChangeGame" },
		{ "head_customize",     "GameUI_GameMenu_Customize" },
		{ "head_gameopts",      "GameUI_MultiplayerAdvanced" },
		{ "head_gamepad",       "GameUI_Joystick" },
		{ "head_gyro",          "Gyro" },
		{ "head_inetgames",     "Internet game" },
		{ "head_lan",           "LAN game" },
		{ "head_load",          "GameUI_LoadGame" },
		{ "head_multi",         "GameUI_Multiplayer" },
		{ "head_newgame",       "GameUI_NewGame" },
		{ "head_practice",      "Practice" },
		{ "head_save",          "GameUI_SaveGame" },
		{ "head_saveload",      "Save\\Load Game" },
		{ "head_touch",         "Touch" },
		{ "head_touch_buttons", "Touch buttons" },
		{ "head_touch_options", "Touch options" },
		{ "head_video",         "GameUI_Video" },
		{ "head_vidmodes",      "Video modes" },
		{ "head_vidoptions",    "Video options" },
	};

	const char *name = strrchr( pic, '/' );
	name = name ? name + 1 : pic;

	for( size_t i = 0; i < ARRAYSIZE( titles ); i++ )
	{
		if( !stricmp( name, titles[i].pic ))
			return L( titles[i].title );
	}
	return nullptr;
}

void CMenuFramework::CMenuBannerBitmap::SetPicture(const char *pic)
{
	if( uiStatic.lowmemory || uiStatic.hideBanners )
		return;

	// BLACKLINE: text mode draws the title in the theme colors (see Draw below)
	if( uiStatic.renderPicbuttonText )
	{
		const char *title = UI_BannerTitle( pic );
		if( title )
			szName = title;
		return;
	}

	image.Load( pic );
}

void CMenuFramework::CMenuBannerBitmap::Draw( Point pt, Size sz )
{
	if( uiStatic.hideBanners )
		return;

	if( image.IsValid() )
	{
		UI_DrawPic( pt, sz, uiColorWhite, image, QM_DRAWADDITIVE );
	}
	else
	{
		// BLACKLINE: big title font with an accent-colored glow under the text
		UI_DrawString( uiStatic.hTitleHeavyBlur, pt,
			sz,
			szName,
			uiPromptFocusColor, m_scChSize,
			QM_LEFT, ETF_ADDITIVE | ETF_NOSIZELIMIT | ETF_FORCECOL );

		UI_DrawString( uiStatic.hTitleLightBlur, pt,
			sz,
			szName,
			uiPromptTextColor, m_scChSize,
			QM_LEFT, ETF_ADDITIVE | ETF_NOSIZELIMIT | ETF_FORCECOL );

		// BLACKLINE: the logo's split rule under the title, half brand blue, half brand red
		// (not while the title is flying in from a button)
		if( sz.w == m_scSize.w && sz.h == m_scSize.h && szName && szName[0] )
		{
			int w = g_FontMgr->GetTextWideScaled( uiStatic.hTitleLightBlur, szName, m_scChSize );
			int t = (int)( 3 * uiStatic.scaleY + 0.5f );
			int y = pt.y + sz.h / 2 + m_scChSize * 3 / 4;
			if( t < 2 ) t = 2;
			if( w < 8 * t ) w = 8 * t;
			UI_FillRect( pt.x, y, w / 2, t, PackRGB( 45, 108, 223 ));
			UI_FillRect( pt.x + w / 2, y, w - w / 2, t, PackRGB( 215, 38, 61 ));
		}
	}
}

void CMenuFramework::CMenuBannerBitmap::Draw()
{
	CMenuFramework *pParent = (CMenuFramework *)Parent();

	if (pParent && (pParent->bannerAnimDirection == ANIM_OPENING || pParent->eTransitionType == ANIM_OPENING))
		return;

	Draw( m_scPos, m_scSize );
}


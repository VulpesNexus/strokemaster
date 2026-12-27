// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420
//
// StrokeMaster is free software: you may redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version. It comes with ABSOLUTELY NO WARRANTY. See the file LICENSE, or
// <https://www.gnu.org/licenses/>, for the full text.
//
// Additional permission under GPL-3.0 section 7: this file may be combined with
// the Adobe InDesign SDK or the Adobe Illustrator SDK, whose sources are
// compiled into every plugin built with them. See LICENSE-EXCEPTION.

// The About window's resource IDs and fixed strings, shared by the panel plugin's resource
// script, StrokeMasterAbout.cpp, and tools/AboutHarness. No InDesign types, so the harness
// builds them too.

#ifndef __STROKEMASTERABOUTRES_H__
#define __STROKEMASTERABOUTRES_H__

#define IDD_STROKEMASTER_ABOUT          101

#define IDC_ABOUT_TITLE                 1001
#define IDC_ABOUT_BODY                  1002
#define IDC_ABOUT_ATTRIB                1003
#define IDC_ABOUT_LEGAL                 1004

// Where the upper band ends, in dialog units.
#define kAboutSplitDlgY                 158

#ifndef RC_INVOKED

// The release, shown in the window's title line. The InDesign and Illustrator plugins share one
// series of numbers: the next release of either takes the next one. Raise it with the version
// numbers in plugin/source/Ise.rc and plugin/ui/IseUI.rc.
#define SM_VERSION_MAJOR    1
#define SM_VERSION_MINOR    2
#define SM_VERSION_PATCH    3
#define SM_WIDEN_(text)     L##text
#define SM_WIDEN(text)      SM_WIDEN_(text)
#define SM_STRINGIFY_(n)    #n
#define SM_STRINGIFY(n)     SM_STRINGIFY_(n)
#define SM_WVERSION         SM_WIDEN(SM_STRINGIFY(SM_VERSION_MAJOR)) L"." \
                            SM_WIDEN(SM_STRINGIFY(SM_VERSION_MINOR)) L"." \
                            SM_WIDEN(SM_STRINGIFY(SM_VERSION_PATCH))

#define SM_COPY             L"\x00A9"   /* U+00A9 copyright sign */
#define SM_REPO_URL         L"https://github.com/VulpesNexus/strokemaster"
#define SM_AUTHOR_URL       L"https://github.com/VulpesNexus"
#define SM_KNOW_URL         SM_REPO_URL L"/blob/main/docs/WHAT_TO_KNOW.md"

#endif // RC_INVOKED

#endif // __STROKEMASTERABOUTRES_H__

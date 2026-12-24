// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420. With an Adobe SDK linking exception: see LICENSE-EXCEPTION.
//========================================================================================
//  Keeps the StrokeMaster panel's implementations from being dead-stripped.
//========================================================================================
#include "VCPlugInHeaders.h"
#include "InterfaceFactory.h"
#include "IseUIID.h"

extern bool16 gFalse;

void DontDeadStrip();

void DontDeadStrip()
{
    if (gFalse)
    {
#include "IseUIFactoryList.h"
    }
}

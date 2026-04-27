// Copyright NALWorlds Team. All Rights Reserved.
// FUWAnimOnnxModel — thin subclass of FUWOnnxModel for UWAnimation module.
// Allows forward declaration (class FUWAnimOnnxModel;) to work correctly.

#pragma once

#include "ML/UWOnnxModel.h"

class FUWAnimOnnxModel : public FUWOnnxModel
{
public:
	using FUWOnnxModel::FUWOnnxModel;
};

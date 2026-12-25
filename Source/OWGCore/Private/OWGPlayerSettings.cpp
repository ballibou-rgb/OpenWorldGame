#include "OWGPlayerSettings.h"

UOWGPlayerSettings& UOWGPlayerSettings::Get()
{
	return *GetMutableDefault<UOWGPlayerSettings>();
}

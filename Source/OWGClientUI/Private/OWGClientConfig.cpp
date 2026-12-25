#include "OWGClientConfig.h"

#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FString UOWGClientConfig::GetServerListUrl()
{
	FString Url;
	if (!FParse::Value(FCommandLine::Get(), TEXT("OWGServerListUrl="), Url))
	{
		Url = GetDefault<UOWGClientConfig>()->ServerListUrl;
	}
	return Url;
}

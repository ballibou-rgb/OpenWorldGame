#include "OWGSession.h"

FString& OWGSession::Ticket()
{
	static FString Value;
	return Value;
}

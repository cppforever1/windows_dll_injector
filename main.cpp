#include "Injector.h"

int main(int argc, char** argv)
{
	Injector injector;
	return static_cast<int>(injector.Inject(argc, argv));
}




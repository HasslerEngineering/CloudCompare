// Example of a plugin action

#include "ccMainAppInterface.h"

namespace Example
{
	// This is an example of an action's method called when the corresponding action
	// is triggered (i.e. the corresponding icon or menu entry is clicked in CC's
	// main interface). You can access most of CC's components (database,
	// 3D views, console, etc.) via the 'appInterface' variable.
	void performActionA( ccMainAppInterface *appInterface )
	{
		if ( appInterface == nullptr )
		{
			// The application interface should have already been initialized when the plugin is loaded
			Q_ASSERT( false );
			
			return;
		}
		
		/*** HERE STARTS THE ACTION ***/

		const ccHObject::Container& selectedEntities = appInterface->getSelectedEntities();

		if ( selectedEntities.size() == 1 && selectedEntities.front() != nullptr )
		{
			appInterface->dispToConsole( QString( "[ExamplePlugin] Action triggered for selected entity: %1" ).arg( selectedEntities.front()->getName() ),
			                             ccMainAppInterface::STD_CONSOLE_MESSAGE );
		}
		else
		{
			appInterface->dispToConsole( "[ExamplePlugin] Action triggered with no single selected entity.",
			                             ccMainAppInterface::STD_CONSOLE_MESSAGE );
		}
	
		/*** HERE ENDS THE ACTION ***/
	}
}

#include "spacemouse.h"

#ifdef __linux__
int is_linux = 1;
#else
int is_linux = 0;
#endif

#ifdef __linux__
	#include "spnav.h"
#elif __has_include(<3DConnexionClient/ConnexionClient.h>)
	#include <3DConnexionClient/ConnexionClient.h>
	#include <3DConnexionClient/ConnexionClientAPI.h>
#else
	#include <ConnexionClient.h>
	#include <ConnexionClientAPI.h>
#endif

SpacemouseDevice* SpacemouseDevice::connected_device = nullptr;

void SpacemouseDevice::_bind_methods() {
	print_line("SpaceMouse Extension 3.0");
	godot::ClassDB::bind_method(godot::D_METHOD("connect"), &SpacemouseDevice::connect);
	godot::ClassDB::bind_method(godot::D_METHOD("disconnect"), &SpacemouseDevice::disconnect);
	godot::ClassDB::bind_method(godot::D_METHOD("get_translation"), &SpacemouseDevice::get_translation);
	godot::ClassDB::bind_method(godot::D_METHOD("get_rotation"), &SpacemouseDevice::get_rotation);
	godot::ClassDB::bind_method(godot::D_METHOD("is_modified"), &SpacemouseDevice::is_modified);
	godot::ClassDB::bind_method(godot::D_METHOD("get_buttons"), &SpacemouseDevice::get_buttons);
	godot::ClassDB::bind_method(godot::D_METHOD("refresh"), &SpacemouseDevice::refresh);
}

SpacemouseDevice::SpacemouseDevice() {
}

SpacemouseDevice::~SpacemouseDevice() {
	disconnect();
}

void SpacemouseDevice::messageHandler(unsigned int productID, unsigned int messageType, void *messageArgument) {
#ifdef __linux__
	// NOT IN LINUX
#else
	if (messageType == kConnexionMsgDeviceState) {
		ConnexionDeviceState *state = (ConnexionDeviceState*) messageArgument;
		if (state->client == connexionClientID) {
			switch (state->command) {
				case kConnexionCmdHandleAxis:
					// convert the mouse coordinates to godot coordinates
					translation = godot::Vector3(state->axis[0], - static_cast<float>(state->axis[2]), state->axis[1]);
					rotation = godot::Vector3(state->axis[3], - static_cast<float>(state->axis[5]), state->axis[4]);
					modified = true;
					if (debug) {
						print_line("Spacemouse handle axis ", translation, rotation);
					}
					break;
				case kConnexionCmdHandleButtons:
					if (debug) {
						print_line("Spacemouse handle button ", state->buttons);
					}
					buttons = state->buttons;
					break;
			}
		}
	} else {
		print_line("message type ", messageType);
	}
#endif
}

void SpacemouseDevice::mouseAdded(unsigned int productID) {
	if (debug) {
		print_line("mouse added: ", productID);
	}
}

void SpacemouseDevice::mouseRemoved(unsigned int productID) {
	if (debug) {
		print_line("mouse removed: ", productID);
	}
}

bool SpacemouseDevice::disconnect() {
#ifdef __linux__

	spnav_close();
	print_line("connexion client disconnected.");

#else
	// Make sure the framework is installed
	if (connexionClientID) {
		UnregisterConnexionClient(connexionClientID);
		connexionClientID = 0;
	}
	connected_device = nullptr;
	CleanupConnexionHandlers();

	print_line("3DConnexion client disconnected.");

#endif

	return true;
}

void on_message(unsigned int productID, unsigned int messageType, void *messageArgument) {
	if (SpacemouseDevice::connected_device) {
		SpacemouseDevice::connected_device->messageHandler(productID, messageType, messageArgument);
	}
}
void on_mouse_added(unsigned int productID) {
	if (SpacemouseDevice::connected_device) {
		SpacemouseDevice::connected_device->mouseAdded(productID);
	}
}

void on_mouse_removed(unsigned int productID) {
	if (SpacemouseDevice::connected_device) {
		SpacemouseDevice::connected_device->mouseRemoved(productID);
	}
}

bool SpacemouseDevice::connect() {
	if (connected_device) {
		print_line("already connected");
		if (connected_device != this) {
			// print_error("Spacemouse device instance mismatch.");
			connected_device = this;
			return true;
		}
		return false;
	}

	if (debug) {
		print_line("installing connexion handlers");
	}

#ifdef __linux__

	if(spnav_open() == -1) {
		print_error("failed to connect to spacenavd: ",0);
		return false;
	}
	char buf[256];
	if(spnav_dev_name(buf, sizeof buf) != -1) {
		print_line("device: ", buf);
	}
	print_line("buttons : ",spnav_dev_buttons());
	print_line("connexion client connected.");
	connected_device = this;

#else	

	// Install message handler and register our client
	int16_t error = SetConnexionHandlers(on_message, on_mouse_added, on_mouse_removed, false);
	if (error) {
		print_error("Failed to set connection handler: ", error);
		return false;
	}

	connexionClientID = RegisterConnexionClient(0L, nullptr, kConnexionClientModeTakeOver, kConnexionMaskAll);

	print_line("Registered 3DConnexion client: ", connexionClientID);
	if (connexionClientID) {
		connected_device = this;
		SetConnexionClientButtonMask(connexionClientID, kConnexionMaskAllButtons);
	}

#endif	

	return true;
}

godot::Vector3 SpacemouseDevice::get_translation() {
	modified = false;
	return translation;
}

godot::Vector3 SpacemouseDevice::get_rotation() {
	modified = false;
	return rotation;
}

bool SpacemouseDevice::is_modified() const {
	return modified;
}

int SpacemouseDevice::get_buttons() const {
	return buttons;
}

bool SpacemouseDevice::get_debug() const {
	return debug;
}

void SpacemouseDevice::set_debug(bool value) {
	debug = value;
}

void SpacemouseDevice::refresh() {
	if (debug) {
		print_line("refresh called.");
	}

#ifdef __linux__
	spnav_event event;

	while(spnav_poll_event(&event))
	{
		switch(event.type)
		{
			case SPNAV_EVENT_DEV:
				if (debug) {
					print_line("SPNAV_EVENT_DEV");
				}

				if(event.dev.op == SPNAV_DEV_ADD) SpacemouseDevice::connected_device->mouseAdded(0);
				if(event.dev.op == SPNAV_DEV_RM)  SpacemouseDevice::connected_device->mouseRemoved(0);
				
				break;
			case SPNAV_EVENT_MOTION:
				if (debug) {
					print_line("MOTION: x = ",event.motion.x," y = ",event.motion.y," z = ",event.motion.z);
					print_line("MOTION: rx = ",event.motion.rx," ry = ",event.motion.ry," rz = ",event.motion.rz);
				}
				translation = godot::Vector3(event.motion.x, event.motion.y, -1 * event.motion.z);
				rotation = godot::Vector3(event.motion.rx, event.motion.ry, -1 * event.motion.rz);
				modified = true;
				break;
			case SPNAV_EVENT_BUTTON:
				if (debug) {
					print_line("BUTTON: ",event.button.press," ",event.button.bnum);
				}
				if(event.button.press == 1)
					buttons = (event.button.bnum + 1);					
				break;
			default:
				break;			
		}
	}

#endif	
}
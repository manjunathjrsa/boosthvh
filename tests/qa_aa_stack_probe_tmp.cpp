#pragma clang optimize off
#pragma clang diagnostic ignored "-Wmicrosoft-goto"
#pragma clang diagnostic ignored "-Wchar-subscripts"
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "advapi32.lib")
#include <__msvc_all_public_headers.hpp>
#include <Windows.h>
#include <TlHelp32.h>
#include "../third_party/Byte_Manager/Byte_Manager.hpp"
#include "../third_party/Redirection_Manager/Redirection_Manager.hpp"
#include "../src/core/Build_Check.hpp"
#include "../src/core/Extended_Interface.hpp"
#include "../src/prediction/Post_Network_Data_Received.hpp"
#include "../src/core/Sounds.hpp"
#include "../src/render/Hit_Marker.hpp"
#include "../src/network/Event_Processor.hpp"
#include "../src/network/Write_Events.hpp"
#include "../src/render/Precache.hpp"
#include "../src/core/Shutdown.hpp"
#include "../src/prediction/Post_Data_Update.hpp"
#include "../src/prediction/Interpolate.hpp"
#include "../src/prediction/Update_Animation.hpp"
#include "../src/prediction/Compute_Torso_Rotation.hpp"
#include "../src/movement/Setup_Move.hpp"
#include "../src/movement/Fall_Damage.hpp"
#include "../src/movement/Finish_Move.hpp"
#include "../src/movement/Item_Post_Frame.hpp"
#include "../src/aim/Weapon_Spread.hpp"
#include "../src/network/Read_Packets.hpp"
#include "../src/network/Move.hpp"
#include "../src/network/Send_Move.hpp"
#include "../src/network/Send_Datagram.hpp"
#include "../src/network/Packet_Start.hpp"
#include "../src/aim/Autowall.hpp"
#include "../src/movement/Strafe.hpp"
#include "../src/render/Studio_Model.hpp"
#include "../src/aim/Lag_Records.hpp"
#include "../src/anti_aim/Anti_Aim.hpp"
#include "../src/network/Copy_Command.hpp"
#include "../src/render/Visuals.hpp"
#include "../src/render/Menu.hpp"
#include <cstdio>
int main(){ std::printf("%f\n", Desync_Choked_Offset(90.f, .01f, 0)); return 0; }

#include <assert.h>
#include <string.h>
#include "../MB001_Control/HardwareProtocol.h"

int main() {
  HardwareCommand command;
  assert(parseCommand("-50,0,100,0", command));
  assert(command.angle == -50 && command.brake == 0 && command.throttle == 100);
  assert(parseCommand("25,1,0,0", command));
  assert(command.brake == 1);
  assert(!parseCommand("0,2,0,0", command));
  assert(!parseCommand("0,100,0,0", command));
  assert(parseCommand("50,1,0,1", command));
  assert(command.brake == 1 && command.emergency == 1);
  char packet[20];
  assert(serializeCommand(command, packet, sizeof(packet)) == strlen("50,1,0,1\n"));
  assert(strcmp(packet, "50,1,0,1\n") == 0);
}

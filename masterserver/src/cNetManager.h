#ifndef _NET_MANAGER_H
#define _NET_MANAGER_H

//le net manager va gerer notre objet Server, ou notre client, ou les 2
//et communiquer le data necessaire aux bonnes entites presente

#include <map>
#include "cMSstruct.h"
#include "cMasterServer.h"
#include "string.h"


class cNetManager
{
private:
	typedef std::map<UINT4, UINT4> RemoteCacheListReqMap;

	RemoteCacheListReqMap cacheRequests; // requester's connection -> connection of the game server it asked

public:
	

	cMasterServer	*Server;			//notre serveur

	cNetManager();
	~cNetManager();


	void	Init();																					//initialise la babonet

	void	SpawnServer(unsigned short listenPort=11114);							//permet de spawner le master server
	//void	Connect(char* ip,unsigned short port);

	void	RetreiveData();
	void	ReceiveServerPacket(char *data,int typeID,UINT4 fromID,int size);

	bool	Update(float elapsed);	//permet de donner du temps a la network

};

#endif

import { io, Socket } from "socket.io-client";

import { MAX_RECONECTION_ATTEMPTS, PUBLIC_API_BASE_URL } from "@/lib/constants";

let sharedSocket: Socket | null = null;

const serverSocket = {
    connected: false,
    id: undefined,
    on: () => serverSocket,
    off: () => serverSocket,
    emit: () => serverSocket,
    connect: () => serverSocket,
    disconnect: () => serverSocket,
} as unknown as Socket;

function createSocket(): Socket {
    const base = new URL(PUBLIC_API_BASE_URL, window.location.href);
    const basePath = base.pathname.replace(/\/+$/, "");

    return io(base.origin, {
        path: `${basePath}/socket.io`,
        transports: ["websocket", "polling"],
        autoConnect: true,
        reconnectionAttempts: MAX_RECONECTION_ATTEMPTS,
        timeout: 10_000,
    });
}

export default function getSocket(): Socket {
    if (typeof window === "undefined") return serverSocket;

    sharedSocket ??= createSocket();
    return sharedSocket;
}

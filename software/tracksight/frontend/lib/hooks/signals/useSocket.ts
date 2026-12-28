import { IS_DEBUG } from "@/lib/constants";
import getSocket from "@/lib/realtime/socket";
import { useEffect, useMemo } from "react";

let listenersAttached = false;

export function useSocket() {
    // Grab the singleton once for this component instance
    const socket = useMemo(() => getSocket(), []);

    // Attach listeners once to avoid stacking logs in StrictMode/HMR
    useEffect(() => {
        if (!listenersAttached) {
            socket.on("connect", () => {
                IS_DEBUG && console.log("Socket connected");
            });
            socket.on("connect_error", (e) => {
                IS_DEBUG && console.log("Socket error:", e);
            });
            socket.on("disconnect", (r) => {
                IS_DEBUG && console.log("Socket disconnected:", r);
            });
            socket.on("sub_ack", () => IS_DEBUG && console.log("Subscription acknowledged"));
            listenersAttached = true;
        }

        // Don't disconnect the singleton on unmount; keep it alive across re-mounts
        return () => {
            /* no-op */
        };
    }, [socket]);

    return socket;
}

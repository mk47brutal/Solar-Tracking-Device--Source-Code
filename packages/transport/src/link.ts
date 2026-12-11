/** A bidirectional byte pipe. Transports are built on top of one. */
export interface Link {
  send(bytes: Uint8Array): void;
  close(): void;
  onMessage(listener: (bytes: Uint8Array) => void): void;
  /** Fires once, whether closed locally or remotely. */
  onClose(listener: () => void): void;
}

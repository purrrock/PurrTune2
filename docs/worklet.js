class PurrWorklet extends AudioWorkletProcessor {
  constructor() {
    super();
    this.chunks = [];
    this.offset = 0;
    this.asked = false;
    this.port.onmessage = (event) => {
      const data = event.data;
      if (!data) return;
      if (data.type === "audio") {
        this.chunks.push(data);
      } else if (data.type === "flush") {
        this.chunks = [];
        this.offset = 0;
        this.asked = false;
      }
    };
  }

  process(_inputs, outputs) {
    const channels = outputs[0];
    const left = channels[0];
    const right = channels[1] || channels[0];
    const count = left.length;
    let filled = 0;
    while (filled < count && this.chunks.length > 0) {
      const chunk = this.chunks[0];
      const avail = chunk.left.length - this.offset;
      const take = Math.min(avail, count - filled);
      left.set(chunk.left.subarray(this.offset, this.offset + take), filled);
      right.set(chunk.right.subarray(this.offset, this.offset + take), filled);
      this.offset += take;
      filled += take;
      if (this.offset >= chunk.left.length) {
        this.chunks.shift();
        this.offset = 0;
      }
    }
    if (filled < count) {
      left.fill(0, filled);
      right.fill(0, filled);
    }
    if (this.chunks.length >= 2) {
      this.asked = false;
    } else if (!this.asked) {
      this.asked = true;
      this.port.postMessage({ type: "need" });
    }
    return true;
  }
}

registerProcessor("purr-worklet", PurrWorklet);

import { Counter, Gauge, Histogram, Registry, collectDefaultMetrics } from '@prometheus-io/client';
import { injectable } from 'inversify';

@injectable()
export class Metrics {
  private readonly registry = new Registry();

  public readonly requests = new Histogram({
    name: 'sillybullet_http_request_seconds',
    help: 'Duration of HTTP requests (event streams are not included)',
    labelNames: ['method', 'status'] as const,
    registers: [this.registry],
  });
  public readonly messages = new Counter({
    name: 'sillybullet_messages_total',
    help: 'Messages saved since the server started',
    labelNames: ['kind'] as const,
    registers: [this.registry],
  });
  public readonly connectedDevices = new Gauge({
    name: 'sillybullet_connected_devices',
    help: 'Open event streams',
    registers: [this.registry],
  });

  /** Process metrics need timers, so they start with the server. */
  public start(): void {
    collectDefaultMetrics({ register: this.registry });
  }

  public get contentType(): string {
    return this.registry.contentType;
  }

  public render(): Promise<string> {
    return this.registry.metrics();
  }
}

import { ConfigLoader } from './config/config-loader.ts';
import { createContainer } from './container.ts';
import type { Database } from './db/database.ts';
import type { ApiServer } from './http/api-server.ts';
import type { Metrics } from './http/metrics.ts';
import { TYPES } from './types.ts';

const container = createContainer(ConfigLoader.load(process.env));
const database = container.get<Database>(TYPES.Database);
const server = container.get<ApiServer>(TYPES.ApiServer);

await database.start();
container.get<Metrics>(TYPES.Metrics).start();
const port = await server.start();
console.log(`SillyBullet server listens on port ${port}`);

const stop = async (): Promise<void> => {
  await server.stop();
  await database.stop();
  process.exit(0);
};
process.once('SIGTERM', () => void stop());
process.once('SIGINT', () => void stop());

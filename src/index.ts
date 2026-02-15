import { NitroModules } from 'react-native-nitro-modules'
import type { NitroGrpc as NitroGrpcSpec } from './specs/nitro-grpc.nitro'

export const NitroGrpc =
  NitroModules.createHybridObject<NitroGrpcSpec>('NitroGrpc')
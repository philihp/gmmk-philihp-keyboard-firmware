// Sends the local time to the keyboard every SYNC_MS.
// Each sync opens the device, writes one report, and closes it again, so the
// program keeps working when you unplug the keyboard, sleep the Mac, or
// change the time zone.
import HID from 'node-hid'
import { isKeyboardRawHid, timePacket } from './time-packet.mjs'

const SYNC_MS = 15_000

const writeTo = (packet) => ({ path }) => {
  const device = new HID.HID(path)
  try {
    device.write(packet)
  } finally {
    device.close()
  }
}

const trySync = (send) => (device) => {
  try {
    send(device)
  } catch (error) {
    console.error(`sync failed for ${device.path}: ${error.message}`)
  }
}

const syncAll = () =>
  HID.devices()
    .filter(isKeyboardRawHid)
    .forEach(trySync(writeTo(timePacket(new Date()))))

syncAll()
setInterval(syncAll, SYNC_MS)

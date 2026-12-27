'use strict';

// Airline by the first three letters of the callsign (ICAO airline code).
// Only airlines often seen around Oslo; others are simply not shown.
const AIRLINES = {
  AFR: 'Air France', AUA: 'Austrian', BAW: 'British Airways', BCS: 'DHL',
  BEL: 'Brussels Airlines', BTI: 'airBaltic', DAL: 'Delta', DLH: 'Lufthansa',
  DTR: 'DAT', EIN: 'Aer Lingus', EJU: 'easyJet', ETH: 'Ethiopian',
  EZY: 'easyJet', FDX: 'FedEx', FIN: 'Finnair', IBE: 'Iberia',
  ICE: 'Icelandair', KLM: 'KLM', LOT: 'LOT', NAX: 'Norwegian',
  NOZ: 'Norwegian', NSZ: 'Norwegian', QTR: 'Qatar Airways', RYR: 'Ryanair',
  SAS: 'SAS', SWR: 'Swiss', SZS: 'SAS', TAP: 'TAP Air Portugal',
  THY: 'Turkish Airlines', TRA: 'Transavia', UAE: 'Emirates', UAL: 'United',
  UPS: 'UPS', VLG: 'Vueling', WIF: 'Widerøe', WMT: 'Wizz Air',
  WZZ: 'Wizz Air',
};

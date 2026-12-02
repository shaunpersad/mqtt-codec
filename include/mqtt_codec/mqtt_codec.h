#ifndef MQTT_CODEC_MQTT_CODEC_H
#define MQTT_CODEC_MQTT_CODEC_H

#include "mqtt.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Sets every setting to 0 and every callback to NULL.
 */
void mqtt_codec_settings_init(mqtt_codec_settings *settings);

/**
 * Prepares a codec for one new Network Connection. The codec keeps the settings pointer, so the settings must
 * outlive the codec. The context is for the caller, and the codec does not read it.
 */
void mqtt_codec_init(mqtt_codec *codec, mqtt_codec_mode mode, mqtt_codec_settings *settings, void *context);

/**
 * Decodes bytes that the peer sent, and runs callbacks for what it finds.
 *
 * Returns:
 * - MQTT_RESULT_DONE when the decoder consumed every byte without an error. The bytes can end inside a packet.
 * - MQTT_RESULT_ERROR when the bytes break a rule of the protocol. decoder.reason_code and decoder.reason_string
 *   describe the error, and decoder.data_parsed is the offset of the byte that caused it. The connection state
 *   becomes MQTT_CODEC_CONNECTION_STATE_CLOSED. The encoder then accepts one packet that reports the error to the
 *   peer: a CONNACK that refuses the connection, if the server has not sent one, or else an MQTT 5.0 DISCONNECT
 *   with a Reason Code of 0x80 or more.
 * - MQTT_RESULT_CLOSE_CONNECTION when the connection must close for a reason other than an error: the decoder read
 *   a whole DISCONNECT, or a CONNACK that refuses the connection. decoder.data_parsed is the offset after that
 *   packet, and the decoder ignores the bytes after it.
 *
 * After it returns MQTT_RESULT_ERROR or MQTT_RESULT_CLOSE_CONNECTION, every later call returns the same result
 * and consumes nothing.
 */
mqtt_result mqtt_codec_decode(mqtt_codec *codec, const mqtt_byte *data, size_t data_length);

/**
 * Encodes one packet to send to the peer.
 *
 * The encoder always sets *length to the number of bytes that the packet needs. When a PUBLISH message has a
 * payload with NULL data, *length leaves out the payload.
 *
 * Returns:
 * - MQTT_RESULT_DONE when it wrote *length bytes to `out`. The codec then updates its connection state.
 * - MQTT_RESULT_BUFFER_TOO_SMALL when `out` is NULL or `capacity` is less than *length. Nothing changes.
 * - MQTT_RESULT_ERROR when the message breaks a rule of the protocol, or a limit that the peer announced.
 *   encoder.reason_code and encoder.reason_string describe the error. Nothing changes. The encoder checks the
 *   message before it checks the buffer, so this result takes precedence over MQTT_RESULT_BUFFER_TOO_SMALL.
 */
mqtt_result mqtt_codec_encode(
    mqtt_codec *codec, const mqtt_message *message, mqtt_byte *out, size_t capacity, size_t *length);

/**
 * Sets the Reason Code and reason string for the error that a callback is about to cause. Call it from a callback,
 * then return MQTT_RESULT_ERROR. Without this call, a callback error has the Reason Code 0x83 (Implementation
 * specific error). Returns MQTT_RESULT_ERROR.
 */
mqtt_result mqtt_codec_fail(mqtt_codec *codec, mqtt_reason_code reason_code, const char *reason_string);

/**
 * Converts an MQTT 5.0 Reason Code to the MQTT 3.1.1 Connect Return Code with the same meaning. A server on an
 * MQTT 3.1.1 connection can use it to answer a CONNECT that the decoder rejected. Reason Codes with no
 * equivalent become MQTT_CONNECT_RETURN_CODE_SERVER_UNAVAILABLE.
 */
mqtt_connect_return_code mqtt_reason_code_to_connect_return_code(mqtt_reason_code reason_code);

/**
 * Builds the packet that reports a decoder error to the peer, after mqtt_codec_decode returns MQTT_RESULT_ERROR.
 * Encode the message, send it, then close the Network Connection.
 *
 * Returns 1 and fills `message` when a reply exists:
 * - A CONNACK, when this is a server that has not sent its CONNACK. On MQTT 3.1.1 it carries the Connect Return
 *   Code from mqtt_reason_code_to_connect_return_code.
 * - Otherwise, on an MQTT 5.0 connection, a DISCONNECT.
 * The reply carries decoder.reason_code when the packet allows it. Otherwise it carries 0x82 (Protocol Error) for
 * 0x93 and 0x94, and 0x80 (Unspecified error) for the other codes.
 *
 * Returns 0 when the protocol has no reply for the error. Close the Network Connection without one.
 */
int mqtt_codec_error_reply(const mqtt_codec *codec, mqtt_message *message);

#ifdef __cplusplus
}
#endif
#endif /* MQTT_CODEC_MQTT_CODEC_H */

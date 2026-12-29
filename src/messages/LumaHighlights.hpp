#pragma once

namespace chatterino {

struct Message;

// Content predicates only. Display preferences never affect activity events or
// the existing highlight, notification, and moderation pipelines.
bool isLumaModeratorMessage(const Message &message);
bool isLumaLinkMessage(const Message &message);

}  // namespace chatterino

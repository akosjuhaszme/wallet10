/* Copyright (c) 2013, 2014 BlackBerry Limited.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
// Modified for Wallet10 (MIT for the changes).
#ifndef APPLICATIONUI_H
#define APPLICATIONUI_H

#include <QObject>

#include "QtClock.h"

namespace wallet { class CardRepository; }
class CardController;
class DocumentController;

class ApplicationUI : public QObject
{
    Q_OBJECT

public:
    explicit ApplicationUI(QObject *parent = 0);
    virtual ~ApplicationUI();

private:
    QtClock m_clock;
    wallet::CardRepository *m_repository;
    CardController *m_cards;
    DocumentController *m_documents;
};

#endif

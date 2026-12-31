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
#include "applicationui.h"
#include "Feedback.h"

#include "BarcodeImage.h"
#include "CardController.h"
#include "DocumentController.h"
#include "SqlCardRepository.h"
#include "wallet/InMemoryCardRepository.h"

#include <QDebug>

#include <bb/cascades/AbstractPane>
#include <bb/cascades/Application>
#include <bb/cascades/QmlDocument>
#include <bb/cascades/SceneCover>

using namespace bb::cascades;

ApplicationUI::ApplicationUI(QObject *parent) :
    QObject(parent),
    m_repository(0),
    m_cards(0),
    m_documents(0)
{
    QString error;
    wallet::SqlCardRepository *sql = new wallet::SqlCardRepository(&error);
    if (sql->isOpen()) {
        m_repository = sql;
    } else {
        // Keep the app usable (cards are lost on exit) rather than showing nothing.
        qWarning() << "Wallet10: could not open the card database:" << error;
        delete sql;
        m_repository = new wallet::InMemoryCardRepository(m_clock);
    }
    m_cards = new CardController(m_repository, m_clock, this);

    m_documents = new DocumentController(this);

    BarcodeImage *barcodes = new BarcodeImage(this);
    Feedback *feedback = new Feedback("akosjuhaszme+bb@gmail.com", "https://github.com/akosjuhaszme/wallet10/issues/new/choose", false, this);
    QmlDocument *qml = QmlDocument::create("asset:///main.qml").parent(this);
    qml->setContextProperty("_cards", m_cards);
    qml->setContextProperty("_docs", m_documents);
    qml->setContextProperty("_barcodes", barcodes);
    qml->setContextProperty("_feedback", feedback);
    if (!qml->hasErrors()) {
        AbstractPane *root = qml->createRootObject<AbstractPane>();
        if (root) {
            Application::instance()->setScene(root);
        }
    }

    QmlDocument *coverQml = QmlDocument::create("asset:///AppCover.qml").parent(this);
    coverQml->setContextProperty("_cards", m_cards);
    coverQml->setContextProperty("_barcodes", barcodes);
    if (!coverQml->hasErrors()) {
        SceneCover *cover = coverQml->createRootObject<SceneCover>();
        if (cover)
            Application::instance()->setCover(cover);
    }
}

ApplicationUI::~ApplicationUI()
{
    delete m_repository;
}

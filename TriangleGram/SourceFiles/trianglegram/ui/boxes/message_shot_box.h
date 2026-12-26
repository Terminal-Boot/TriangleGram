// Copyright @Radolyn, 2026
#pragma once

#include "trianglegram/features/message_shot/message_shot.h"
#include "ui/layers/box_content.h"

class MessageShotBox : public Ui::BoxContent
{
public:
	MessageShotBox(QWidget *parent, TriangleGramFeatures::MessageShot::ShotConfig config);

	bool tookShot() const {
		return _tookShot;
	}

protected:
	void prepare() override;

private:
	void setupContent();

	TriangleGramFeatures::MessageShot::ShotConfig _config;
	std::shared_ptr<style::palette> _selectedPalette;

	bool _tookShot = false;
};

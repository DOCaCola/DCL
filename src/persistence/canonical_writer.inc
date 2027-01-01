// Normalization validates every string and bounds the ownership recursion before emission.
class TJsonWriter
{
public:
	struct TContainer
	{
		char End;
		bool Empty = true;
	};

	explicit TJsonWriter(const TFormLimits& Bounds)
		: Limits(Bounds)
	{
	}

	TContainer& Section(TContainer& Parent, std::optional<TContainer>& Section, std::string_view Name)
	{
		if (!Section)
		{
			Key(Parent, Name);
			Section = Object();
		}
		return *Section;
	}

	void EndSection(const std::optional<TContainer>& Section)
	{
		if (Section)
			End(*Section);
	}

	const TFormLimits& Limits;

	TContainer Object()
	{
		Append("{");
		++Depth_;
		return { '}' };
	}

	TContainer Array()
	{
		Append("[");
		++Depth_;
		return { ']' };
	}

	void Next(TContainer& Container)
	{
		if (!Container.Empty)
			Append(",");
		Newline();
		Container.Empty = false;
	}

	void Key(TContainer& Container, std::string_view Name)
	{
		Next(Container);
		String(Name);
		Append(": ");
	}

	void End(const TContainer& Container)
	{
		--Depth_;
		if (!Container.Empty)
			Newline();
		const char End = Container.End;
		Append(std::string_view(&End, 1));
	}

	template<class T>
	void Member(TContainer& O, std::string_view KeyName, T Value, T Fallback)
	{
		if (Value == Fallback)
			return;
		Key(O, KeyName);
		if constexpr (std::same_as<T, bool>)
			Boolean(Value);
		else
			Integer(Value);
	}

	template<class T, class Names>
	void Enum(TContainer& O, std::string_view KeyName, T Value, T Fallback, const Names& Symbols)
	{
		if (Value == Fallback)
			return;
		Key(O, KeyName);
		String(Symbols.at(static_cast<unsigned>(Value)));
	}

	void Null()
	{
		Append("null");
	}

	void Boolean(bool Value)
	{
		Append(Value ? "true" : "false");
	}

	void Preserved(std::string_view Value)
	{
		Append(Value);
	}

	void EnterPreservedNode()
	{
		++Depth_;
	}

	void LeavePreservedNode()
	{
		--Depth_;
	}

	void Integer(std::int64_t Value)
	{
		std::array<char, 21> Buffer{};
		const auto Result = std::to_chars(Buffer.data(), Buffer.data() + Buffer.size(), Value);
		Append(std::string_view(Buffer.data(), static_cast<std::size_t>(Result.ptr - Buffer.data())));
	}

	void String(std::string_view Text)
	{
		Detail::WriteJsonString(Text,
			[&](std::string_view Value)
			{
				Append(Value);
			});
	}

	std::string Finish()
	{
		Append("\n");
		return std::move(Output_);
	}

private:
	void Append(std::string_view Text)
	{
		if (Text.size() > Limits.InputBytes - Output_.size())
			Fail(E::LimitExceeded, "", "Canonical output within inclusive input byte limit");
		Output_.append(Text);
	}

	void Newline()
	{
		Append("\n");
		for (std::size_t I = 0; I < Depth_; ++I)
			Append("  ");
	}

	std::string Output_ = "";
	std::size_t Depth_ = 0;
};

class TCanonicalWriter : public TJsonWriter
{
public:
	TCanonicalWriter(const TFormLimits& Bounds, const TFormClassCatalog& Catalog, const TFormDocumentData& Data, bool Fragment = false)
		: TJsonWriter(Bounds)
		, Fragment(Fragment)
		, Classes(Catalog)
	{
		if (!Fragment)
			Paths = FormOwnershipPaths(Data);
		std::map<std::string_view, std::int64_t> Counts;
		for (const auto& Node : Data.Nodes)
			if (Node.Parent.Id && Detail::HasTabOrder(Catalog, Node))
				DefaultTabOrders.emplace(Node.Id, Counts[*Node.Parent.Id]++);
	}

	const bool Fragment;
	std::map<std::string_view, std::string> Paths;

	std::string_view Target(std::string_view Id) const
	{
		return Fragment ? Id : std::string_view(Paths.at(Id));
	}

	bool IsDefaultTabOrder(const TFormNode& Node, const TFormProperty& P) const
	{
		if (P.Name != "TabOrder")
			return false;
		const auto It = DefaultTabOrders.find(Node.Id);
		return It != DefaultTabOrders.end() && std::get<std::int64_t>(P.Value) == It->second;
	}

	std::map<std::string_view, std::int64_t> DefaultTabOrders;
	const TFormClassCatalog& Classes;
};

template<class Range, class Emit>
void WriteArray(TJsonWriter& W, const Range& Values, Emit&& Element)
{
	auto Array = W.Array();
	for (const auto& Value : Values)
	{
		W.Next(Array);
		Element(Value);
	}
	W.End(Array);
}

template<class Range>
void WriteStrings(TCanonicalWriter& W, const Range& Values)
{
	WriteArray(W, Values,
		[&](const auto& Value)
		{
			W.String(Value);
		});
}

void WriteTyped(TCanonicalWriter& W, const std::int64_t& V)
{
	W.Integer(V);
}

void WriteTyped(TCanonicalWriter& W, const bool& V)
{
	W.Boolean(V);
}

void WriteTyped(TCanonicalWriter& W, const TIndexSet& V)
{
	WriteArray(W, V.GetValues(),
		[&](std::size_t I)
		{
			W.Integer(static_cast<std::int64_t>(I));
		});
}

void WriteTyped(TCanonicalWriter& W, const std::string& V)
{
	W.String(V);
}

void WriteTyped(TCanonicalWriter& W, const TControlGeometry& V, const TPropertyValue* Default)
{
	auto O = W.Object();
	const auto& Base = std::get<TControlGeometry>(*Default);
	std::visit(
		[&](const auto& G)
		{
			using K = std::decay_t<decltype(G)>;
			const auto& D = std::get<K>(Base);
			if constexpr (std::same_as<K, TChildGeometry>)
			{
				W.Member(O, "x", G.Position.X, D.Position.X);
				W.Member(O, "y", G.Position.Y, D.Position.Y);
				const auto Extent = [&](std::string_view Key, auto Size, auto Fallback)
				{
					if (Size == Fallback)
						return;
					W.Key(O, Key);
					if (Size)
						W.Integer(*Size);
					else
						W.Null();
				};
				Extent("width", G.Width, D.Width);
				Extent("height", G.Height, D.Height);
			}
			else if constexpr (std::same_as<K, TFormGeometry>)
			{
				W.Member(O, "x", G.DesktopPosition.X, D.DesktopPosition.X);
				W.Member(O, "y", G.DesktopPosition.Y, D.DesktopPosition.Y);
				W.Member(O, "clientWidth", G.ClientSize.Width, D.ClientSize.Width);
				W.Member(O, "clientHeight", G.ClientSize.Height, D.ClientSize.Height);
			}
		},
		V);
	W.End(O);
}

void WriteTyped(TCanonicalWriter& W, const TFontValue& V, const TFontValue& D)
{
	if (const auto* Font = std::get_if<TExplicitFont>(&V))
	{
		auto O = W.Object();
		const auto* Base = std::get_if<TExplicitFont>(&D);
		if (!Base || Font->Family != Base->Family)
		{
			W.Key(O, "family");
			W.String(EncodeUtf8(Font->Family, "/family"));
		}
		if (!Base || Font->PointSize64 != Base->PointSize64)
		{
			W.Key(O, "pointSize");
			W.Preserved(GridTrackText(Font->PointSize64 / 64.0));
		}
		W.Member(O, "weight", Font->Weight, Base ? Base->Weight : 400);
		W.Member(O, "italic", Font->Italic, Base && Base->Italic);
		W.Member(O, "underline", Font->Underline, Base && Base->Underline);
		W.Member(O, "strikeOut", Font->StrikeOut, Base && Base->StrikeOut);
		W.End(O);
	}
	else
		W.String(std::holds_alternative<TParentFont>(V) ? "Parent" : "SystemMessage");
}

void WriteTyped(TCanonicalWriter& W, const TFormAccessibleText& V)
{
	if (const auto* Text = std::get_if<TFormExplicitAccessibleText>(&V))
		W.String(Text->Text);
	else
		W.Null();
}

void WriteTyped(TCanonicalWriter& W, const TAccessibleRole& V)
{
	W.String(Detail::AccessibleRoleName(V));
}

void WriteTyped(TCanonicalWriter& W, const TColorValue& V)
{
	if (const auto* System = std::get_if<TSystemColor>(&V))
		W.String(Detail::SystemColorName(*System));
	else if (const auto* Rgb = std::get_if<TRgbColor>(&V))
	{
		const auto Hex = Detail::RgbColorHex(*Rgb);
		W.String({ Hex.data(), Hex.size() });
	}
	else
		W.String("Parent");
}

void WriteTyped(TCanonicalWriter& W, const TPenValue& V, const TPenValue& D)
{
	auto O = W.Object();
	if (V.Color != D.Color)
	{
		W.Key(O, "color");
		WriteTyped(W, V.Color);
	}
	W.Member(O, "width", V.Width, D.Width);
	W.Enum(O, "style", V.Style, D.Style, PenStyles);
	W.Enum(O, "mode", V.Mode, D.Mode, PenModes);
	W.End(O);
}

void WriteTyped(TCanonicalWriter& W, const TBrushValue& V, const TBrushValue& D)
{
	auto O = W.Object();
	if (V.Color != D.Color)
	{
		W.Key(O, "color");
		WriteTyped(W, V.Color);
	}
	W.Enum(O, "style", V.Style, D.Style, BrushStyles);
	W.End(O);
}

void WriteTyped(TCanonicalWriter& W, const TInsets& V, const TInsets& D)
{
	auto O = W.Object();
	W.Member(O, "left", V.Left, D.Left);
	W.Member(O, "top", V.Top, D.Top);
	W.Member(O, "right", V.Right, D.Right);
	W.Member(O, "bottom", V.Bottom, D.Bottom);
	W.End(O);
}

void WriteTyped(TCanonicalWriter& W, const TControlScrollBarValue& V, const TControlScrollBarValue& D)
{
	auto O = W.Object();
	W.Member(O, "increment", V.Increment, D.Increment);
	W.Member(O, "margin", V.Margin, D.Margin);
	W.Member(O, "range", V.Range, D.Range);
	W.Member(O, "tracking", V.Tracking, D.Tracking);
	W.Member(O, "visible", V.Visible, D.Visible);
	W.End(O);
}

void WriteTyped(TCanonicalWriter& W, const TDocumentReference& V)
{
	if (!V.Module.empty())
	{
		auto Object = W.Object();
		W.Key(Object, "$ref");
		W.String(V.Path);
		W.Key(Object, "module");
		W.String(V.Module);
		W.End(Object);
	}
	else if (!V.Id)
		W.Null();
	else
	{
		auto Object = W.Object();
		W.Key(Object, "$ref");
		W.String(W.Target(*V.Id));
		W.End(Object);
	}
}

void WriteTyped(TCanonicalWriter& W, const TFormStringList& V)
{
	WriteStrings(W, V.GetValues());
}

void WriteTyped(TCanonicalWriter& W, const TTrendSeries& V)
{
	WriteArray(W, V,
		[&](const auto& Record)
		{
			auto O = W.Object();
			const TTrendSeriesStyle Defaults{};
			if (Record.LineColor != Defaults.LineColor)
			{
				W.Key(O, "lineColor");
				WriteTyped(W, Record.LineColor);
			}
			if (Record.FillColor != Defaults.FillColor)
			{
				W.Key(O, "fillColor");
				WriteTyped(W, Record.FillColor);
			}
			if (Record.Filled != Defaults.Filled)
			{
				W.Key(O, "filled");
				W.Boolean(Record.Filled);
			}
			if (Record.LineStyle != Defaults.LineStyle)
			{
				W.Key(O, "lineStyle");
				W.String(std::array{ "Solid", "Dashed" }.at(static_cast<unsigned>(Record.LineStyle)));
			}
			if (Record.LineWidth != Defaults.LineWidth)
			{
				W.Key(O, "lineWidth");
				W.Integer(Record.LineWidth);
			}
			if (Record.FillOpacity != Defaults.FillOpacity)
			{
				W.Key(O, "fillOpacity");
				W.Integer(Record.FillOpacity);
			}
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const TOptionalTrendReferenceLine& V, const TOptionalTrendReferenceLine& D)
{
	if (!V)
	{
		W.Null();
		return;
	}
	const auto& Record = *V;
	auto O = W.Object();
	const auto Defaults = D.value_or(TTrendReferenceLine{});
	if (Record.Percent != Defaults.Percent)
	{
		W.Key(O, "percent");
		W.Preserved(GridTrackText(Record.Percent));
	}
	if (Record.LineColor != Defaults.LineColor)
	{
		W.Key(O, "lineColor");
		WriteTyped(W, Record.LineColor);
	}
	if (Record.Label != Defaults.Label)
	{
		W.Key(O, "label");
		W.String(EncodeUtf8(Record.Label, "label"));
	}
	if (Record.LabelColor != Defaults.LabelColor)
	{
		W.Key(O, "labelColor");
		WriteTyped(W, Record.LabelColor);
	}
	W.End(O);
}

void WriteTyped(TCanonicalWriter& W, const TTrendScale& V, const TTrendScale& D)
{
	auto O = W.Object();
	const auto& Defaults = D;
	if (V.Mode != Defaults.Mode)
	{
		W.Key(O, "mode");
		W.String(std::array{ "Fixed", "Automatic" }.at(static_cast<unsigned>(V.Mode)));
	}
	if (V.Minimum != Defaults.Minimum)
	{
		W.Key(O, "minimum");
		W.Preserved(GridTrackText(V.Minimum));
	}
	if (V.Maximum != Defaults.Maximum)
	{
		W.Key(O, "maximum");
		W.Preserved(GridTrackText(V.Maximum));
	}
	W.End(O);
}

void WriteTyped(TJsonWriter& W, const TGestureDefinitions& V)
{
	WriteArray(W, V.GetValues(),
		[&](const TGestureDefinition& G)
		{
			auto O = W.Object();
			W.Key(O, "id");
			W.Integer(G.GestureID);
			W.Key(O, "name");
			W.String(EncodeUtf8(G.Name, "/name"));
			W.Member(O, "deviation", G.Deviation, TGestureDefinition{}.Deviation);
			W.Member(O, "errorMargin", G.ErrorMargin, TGestureDefinition{}.ErrorMargin);
			W.Key(O, "points");
			WriteArray(W, G.Points,
				[&](TGesturePoint P)
				{
					WriteArray(W, std::array{ P.X, P.Y },
						[&](int V)
						{
							W.Integer(V);
						});
				});
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const TDataGridColumns& V)
{
	WriteArray(W, V.GetValues(),
		[&](const auto& Record)
		{
			auto O = W.Object();
			const TDataGridColumn Defaults{};
			if (Record.Caption != Defaults.Caption)
			{
				W.Key(O, "caption");
				W.String(EncodeUtf8(Record.Caption, "caption"));
			}
			if (Record.Width != Defaults.Width)
			{
				W.Key(O, "width");
				W.Integer(Record.Width);
			}
			if (Record.MinWidth != Defaults.MinWidth)
			{
				W.Key(O, "minWidth");
				W.Integer(Record.MinWidth);
			}
			if (Record.Field != Defaults.Field)
			{
				W.Key(O, "field");
				W.Integer(Record.Field);
			}
			if (!Record.Hint.empty())
			{
				W.Key(O, "hint");
				W.String(EncodeUtf8(Record.Hint, "hint"));
			}
			if (Record.ImageField != Defaults.ImageField)
			{
				W.Key(O, "imageField");
				W.Integer(Record.ImageField);
			}
			if (Record.Kind != Defaults.Kind)
			{
				W.Key(O, "kind");
				W.String(std::array{ "Text", "Integer", "Float", "Currency", "Date", "Time", "DateTime" }.at(static_cast<unsigned>(Record.Kind)));
			}
			if (!Record.Format.empty())
			{
				W.Key(O, "format");
				W.String(EncodeUtf8(Record.Format, "format"));
			}
			if (Record.Alignment)
			{
				W.Key(O, "alignment");
				W.String(std::array{ "Left", "Right", "Center" }.at(static_cast<unsigned>(*Record.Alignment)));
			}
			if (Record.Visible != Defaults.Visible)
			{
				W.Key(O, "visible");
				W.Boolean(Record.Visible);
			}
			if (Record.Enabled != Defaults.Enabled)
			{
				W.Key(O, "enabled");
				W.Boolean(Record.Enabled);
			}
			if (Record.Selectable != Defaults.Selectable)
			{
				W.Key(O, "selectable");
				W.Boolean(Record.Selectable);
			}
			if (Record.Empty != Defaults.Empty)
			{
				W.Key(O, "empty");
				W.Boolean(Record.Empty);
			}
			if (Record.VerticalHeader != Defaults.VerticalHeader)
			{
				W.Key(O, "verticalHeader");
				W.Boolean(Record.VerticalHeader);
			}
			if (Record.AllowFilter != Defaults.AllowFilter)
			{
				W.Key(O, "allowFilter");
				W.Boolean(Record.AllowFilter);
			}
			if (Record.Footer != Defaults.Footer)
			{
				W.Key(O, "footer");
				W.String(EncodeUtf8(DataGridFooterNames.at(static_cast<unsigned>(Record.Footer)), "footer"));
			}
			if (!Record.FooterText.empty())
			{
				W.Key(O, "footerText");
				W.String(EncodeUtf8(Record.FooterText, "footerText"));
			}
			if (Record.Presentation != Defaults.Presentation)
			{
				W.Key(O, "presentation");
				W.String(EncodeUtf8(DataGridPresentationNames.at(static_cast<unsigned>(Record.Presentation)), "presentation"));
			}
			if (Record.Editor != Defaults.Editor)
			{
				W.Key(O, "editor");
				W.String(EncodeUtf8(DataGridEditorNames.at(static_cast<unsigned>(Record.Editor)), "editor"));
			}
			if (Record.WordWrap)
			{
				W.Key(O, "wordWrap");
				W.Boolean(true);
			}
			if (Record.Frozen != Defaults.Frozen)
			{
				W.Key(O, "frozen");
				W.Boolean(Record.Frozen);
			}
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const THeaderSections& V)
{
	WriteArray(W, V.GetValues(),
		[&](const auto& Record)
		{
			auto O = W.Object();
			const THeaderSection Defaults{};
			if (Record.Text != Defaults.Text)
			{
				W.Key(O, "text");
				W.String(EncodeUtf8(Record.Text, "text"));
			}
			if (Record.Width != Defaults.Width)
			{
				W.Key(O, "width");
				W.Integer(Record.Width);
			}
			if (Record.MinWidth != Defaults.MinWidth)
			{
				W.Key(O, "minWidth");
				W.Integer(Record.MinWidth);
			}
			if (Record.MaxWidth != Defaults.MaxWidth)
			{
				W.Key(O, "maxWidth");
				W.Integer(Record.MaxWidth);
			}
			if (Record.Alignment != Defaults.Alignment)
			{
				W.Key(O, "alignment");
				W.String(std::array{ "Left", "Right", "Center" }.at(static_cast<unsigned>(Record.Alignment)));
			}
			if (Record.ImageIndex != Defaults.ImageIndex)
			{
				W.Key(O, "imageIndex");
				W.Integer(Record.ImageIndex);
			}
			if (Record.AllowClick != Defaults.AllowClick)
			{
				W.Key(O, "allowClick");
				W.Boolean(Record.AllowClick);
			}
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const TValueItemProps& V)
{
	WriteArray(W, V.GetValues(),
		[&](const auto& Record)
		{
			auto O = W.Object();
			const TValueItemProp Defaults{};
			W.Key(O, "key");
			W.String(EncodeUtf8(Record.Key, "key"));
			if (Record.EditMask != Defaults.EditMask)
			{
				W.Key(O, "editMask");
				W.String(EncodeUtf8(Record.EditMask, "editMask"));
			}
			if (Record.EditStyle != Defaults.EditStyle)
			{
				W.Key(O, "editStyle");
				W.String(std::array{ "Simple", "PickList", "Ellipsis" }.at(static_cast<unsigned>(Record.EditStyle)));
			}
			if (Record.PickList != Defaults.PickList)
			{
				W.Key(O, "pickList");
				WriteArray(W, Record.PickList.GetValues(),
					[&](const auto& S)
					{
						W.String(EncodeUtf8(S, "pickList"));
					});
			}
			if (Record.ReadOnly != Defaults.ReadOnly)
			{
				W.Key(O, "readOnly");
				W.Boolean(Record.ReadOnly);
			}
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const TGridTracks& V)
{
	WriteArray(W, V.GetValues(),
		[&](const auto& Record)
		{
			auto O = W.Object();
			const TGridTrack Defaults{};
			if (Record.SizeStyle != Defaults.SizeStyle)
			{
				W.Key(O, "sizeStyle");
				W.String(std::array{ "Absolute", "Percent", "Auto" }.at(static_cast<unsigned>(Record.SizeStyle)));
			}
			if (Record.Value != Defaults.Value)
			{
				W.Key(O, "value");
				W.Preserved(GridTrackText(Record.Value));
			}
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const TComboExItems& V)
{
	WriteArray(W, V.GetValues(),
		[&](const auto& Record)
		{
			auto O = W.Object();
			const TComboExItem Defaults{};
			if (Record.Caption != Defaults.Caption)
			{
				W.Key(O, "caption");
				W.String(EncodeUtf8(Record.Caption, "caption"));
			}
			if (Record.ImageIndex != Defaults.ImageIndex)
			{
				W.Key(O, "imageIndex");
				W.Integer(Record.ImageIndex);
			}
			if (Record.SelectedImageIndex != Defaults.SelectedImageIndex)
			{
				W.Key(O, "selectedImageIndex");
				W.Integer(Record.SelectedImageIndex);
			}
			if (Record.OverlayImageIndex != Defaults.OverlayImageIndex)
			{
				W.Key(O, "overlayImageIndex");
				W.Integer(Record.OverlayImageIndex);
			}
			if (Record.Indent != Defaults.Indent)
			{
				W.Key(O, "indent");
				W.Integer(Record.Indent);
			}
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const TFormStatusBarPanelCollection& V)
{
	WriteArray(W, V.GetValues(),
		[&](const auto& Record)
		{
			auto O = W.Object();
			const TFormStatusBarPanel Defaults{};
			if (Record.Control)
			{
				W.Key(O, "control");
				WriteTyped(W, TDocumentReference(*Record.Control));
			}
			if (Record.Text != Defaults.Text)
			{
				W.Key(O, "text");
				W.String(Record.Text);
			}
			if (Record.Width != Defaults.Width)
			{
				W.Key(O, "width");
				W.Integer(Record.Width);
			}
			if (Record.Kind != Defaults.Kind)
			{
				W.Key(O, "kind");
				W.String(std::array{ "Normal", "Information", "Warning", "Error" }.at(static_cast<unsigned>(Record.Kind)));
			}
			if (Record.Bevel != Defaults.Bevel)
			{
				W.Key(O, "bevel");
				W.String(std::array{ "Lowered", "None", "Raised" }.at(static_cast<unsigned>(Record.Bevel)));
			}
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const TFormFileDialogFilterCollection& V)
{
	WriteArray(W, V.GetValues(),
		[&](const auto& F)
		{
			auto O = W.Object();
			W.Key(O, "caption");
			W.String(F.Caption);
			W.Key(O, "pattern");
			W.String(F.Pattern);
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const TFormListColumnCollection& V)
{
	WriteArray(W, V.GetValues(),
		[&](const auto& C)
		{
			auto O = W.Object();
			if (!C.Text.empty())
			{
				W.Key(O, "text");
				W.String(C.Text);
			}
			W.Member(O, "width", C.Width, TFormListColumn{}.Width);
			if (C.Alignment != THeaderAlignment::Left)
			{
				W.Key(O, "alignment");
				W.String(C.Alignment == THeaderAlignment::Right ? "Right" : "Center");
			}
			if (C.SortIndicator != TListSortIndicator::None)
			{
				W.Key(O, "sortIndicator");
				W.String(C.SortIndicator == TListSortIndicator::Ascending ? "Ascending" : "Descending");
			}
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const TFormListItemCollection& V)
{
	WriteArray(W, V.GetValues(),
		[&](const auto& I)
		{
			auto O = W.Object();
			W.Key(O, "key");
			W.String(I.Key);
			if (!I.Text.empty())
			{
				W.Key(O, "text");
				W.String(I.Text);
			}
			if (!I.GroupKey.empty())
			{
				W.Key(O, "groupKey");
				W.String(I.GroupKey);
			}
			if (I.ImageIndex)
			{
				W.Key(O, "imageIndex");
				W.Integer(static_cast<std::int64_t>(*I.ImageIndex));
			}
			if (!I.SubItems.empty())
			{
				W.Key(O, "subItems");
				WriteStrings(W, I.SubItems);
			}
			W.Member(O, "enabled", I.Enabled, true);
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const TFormListGroupCollection& V)
{
	WriteArray(W, V.GetValues(),
		[&](const auto& G)
		{
			auto O = W.Object();
			W.Key(O, "key");
			W.String(G.Key);
			if (!G.Text.empty())
			{
				W.Key(O, "text");
				W.String(G.Text);
			}
			W.Member(O, "collapsible", G.Collapsible, true);
			W.Member(O, "collapsed", G.Collapsed, false);
			W.End(O);
		});
}

void WriteTyped(TCanonicalWriter& W, const TImageCollection& V, bool SingleImage)
{
	if (SingleImage && !V.GetCount())
	{
		W.Null();
		return;
	}
	if (SingleImage && V.GetCount() != 1)
		Fail(E::InvalidValue, "", "A single image asset");
	std::optional<TCanonicalWriter::TContainer> Images;
	if (!SingleImage)
		Images = W.Array();
	for (std::size_t I = 0; I < V.GetCount(); ++I)
	{
		if (Images)
			W.Next(*Images);
		auto Image = W.Object();
		W.Key(Image, "variants");
		auto Resolutions = W.Array();
		const auto& Asset = V.GetAsset(I);
		for (std::size_t J = 0; J < Asset.GetVariantCount(); ++J)
		{
			W.Next(Resolutions);
			const auto& Entry = Asset.GetVariant(J);
			auto O = W.Object();
			if (Entry.GetKind() != TImageKind::Png)
			{
				W.Key(O, "width");
				W.Integer(Entry.GetWidth());
				W.Key(O, "height");
				W.Integer(Entry.GetHeight());
				W.Key(O, "kind");
			}
			const auto Bytes = [&](std::string_view Key, std::span<const std::byte> Value)
			{
				W.Key(O, Key);
				W.String(EncodeImageBase64(Value));
			};
			std::visit(
				[&](const auto& Source)
				{
					using S = std::decay_t<decltype(Source)>;
					if constexpr (std::same_as<S, TPngImageView>)
					{
						Bytes("png", Source.Png);
					}
					else if constexpr (std::same_as<S, TColorIconView>)
					{
						W.String("colorIcon");
						W.Key(O, "format");
						W.String(Source.Format == TImagePixelFormat::Bgr24 ? "bgr24" : "bgra32");
						Bytes("pixels", Source.Pixels);
						Bytes("and", Source.AndMask);
					}
					else if constexpr (std::same_as<S, TMonochromeIconView>)
					{
						W.String("monoIcon");
						Bytes("and", Source.AndMask);
						Bytes("xor", Source.XorMask);
					}
					else
					{
						W.String("bitmap");
						W.Key(O, "alpha");
						W.String(Source.Alpha == TBitmapAlphaMode::Opaque    ? "opaque"
								: Source.Alpha == TBitmapAlphaMode::Straight ? "straight"
																			 : "premultiplied");
						Bytes("pixels", Source.Pixels);
						if (Source.Mask)
							Bytes("mask", *Source.Mask);
					}
				},
				Entry.GetSource());
			W.End(O);
		}
		W.End(Resolutions);
		W.End(Image);
	}
	W.EndSection(Images);
}

void WriteValue(TCanonicalWriter& W, const TFormValue& Value, const TPropertyValue* Default, bool SingleImage)
{
	std::visit(
		[&](const auto& V)
		{
			using T = std::decay_t<decltype(V)>;
			if constexpr (std::same_as<T, TControlGeometry>)
				WriteTyped(W, V, Default);
			else if constexpr (std::same_as<T, TImageCollection>)
				WriteTyped(W, V, SingleImage);
			else if constexpr (std::same_as<T, TFontValue> || std::same_as<T, TPenValue> || std::same_as<T, TBrushValue> ||
				std::same_as<T, TInsets> || std::same_as<T, TControlScrollBarValue> || std::same_as<T, TOptionalTrendReferenceLine> ||
				std::same_as<T, TTrendScale>)
				WriteTyped(W, V, std::get<T>(*Default));
			else
				WriteTyped(W, V);
		},
		Value);
}

void WriteProperty(TCanonicalWriter& W, const TClassDescriptor& Type, const TFormProperty& Property, const TPropertyValue* Base = nullptr)
{
	const auto* Descriptor = Type.FindProperty(Property.Name);
	const auto Members = Descriptor->GetSetMembers();
	if (Descriptor->GetWireFormat() == TPropertyWireFormat::Number || Descriptor->GetWireFormat() == TPropertyWireFormat::Decimal)
	{
		const auto& Token = std::get<std::string>(Property.Value);
		if (!nlohmann::json::accept(Token) || Token.empty() || (Token.front() != '-' && (Token.front() < '0' || Token.front() > '9')))
			Fail(E::InvalidValue, Property.Name, "Valid JSON number", Token);
		W.Preserved(Token);
		return;
	}
	if (Descriptor->GetKind() == TValueKind::Integer && Members.empty() && !Descriptor->GetChoices().empty())
	{
		const auto Choices = Descriptor->GetChoices();
		const auto It = std::ranges::find_if(Choices,
			[&](const auto& Choice)
			{
				return std::get<std::int64_t>(Choice.Value) == std::get<std::int64_t>(Property.Value);
			});
		if (It == Choices.end())
			Fail(E::InvalidValue, Property.Name, "Declared enumeration value");
		W.String(EncodeUtf8(It->WireName, Property.Name));
		return;
	}
	if (Members.empty() || Descriptor->GetKind() != TValueKind::Integer)
	{
		WriteValue(W, Property.Value, Base ? Base : Type.FindDefault(Property.Name), Descriptor->GetWireFormat() == TPropertyWireFormat::SingleImage);
		return;
	}
	const auto Names = SetMemberNames(Members, std::get<std::int64_t>(Property.Value));
	ValidateDocumentValue(TFormValue{ Names }, Property.Name, W.Limits);
	WriteStrings(W, Names.GetValues());
}

void WriteNode(TCanonicalWriter& W, const TFormDocumentData& Data, std::size_t Index);

void WriteOpaqueNode(TCanonicalWriter& W, const TFormDocumentData& Data, std::size_t Index)
{
	const auto& Node = Data.Nodes[Index];
	const auto& Stored = Detail::TOpaqueFormAccess::Get(*Node.Opaque);
	enum class TKind
	{
		Id,
		InsertId,
		RemoveId,
		Name,
		Parent,
		Components,
		InsertComponents,
		Reference
	};

	struct TPatch
	{
		Detail::TFormSourceSpan Span;
		TKind Kind;
		std::size_t Reference = 0;
	};

	std::vector<TPatch> Patches(0);
	Patches.reserve(4);
	if (W.Fragment && !Stored.Identity.End)
		Patches.push_back({ { 1, 1 }, TKind::InsertId });
	else if (!W.Fragment && Stored.Identity.End)
		Patches.push_back({ Stored.IdentityMember, TKind::RemoveId });
	else if (W.Fragment && Node.Id != Stored.OriginalId)
		Patches.push_back({ Stored.Identity, TKind::Id });
	for (const auto& Token : Stored.ReferenceTokens)
	{
		const auto& Target = W.Target(Stored.References[Token.Reference].GetId());
		if (Token.Original != Target)
			Patches.push_back({ Token.Span, TKind::Reference, Token.Reference });
	}
	if (Node.Name != Stored.OriginalName)
		Patches.push_back({ Stored.Name, TKind::Name });
	if (Node.Parent.Id || Node.Parent != Stored.OriginalParent)
		Patches.push_back({ Stored.Parent, TKind::Parent });
	if (Stored.Components.End && (Stored.HadChildren || !Node.Components.empty()))
		Patches.push_back({ Stored.Components, TKind::Components });
	if (!Stored.Components.End && !Node.Components.empty())
		Patches.push_back({ { Stored.Node.End - 1, Stored.Node.End - 1 }, TKind::InsertComponents });
	std::sort(Patches.begin(), Patches.end(),
		[](const auto& A, const auto& B)
		{
			return A.Span.Begin < B.Span.Begin;
		});
	auto Cursor = Stored.Node.Begin;
	W.EnterPreservedNode();
	for (const auto& Patch : Patches)
	{
		W.Preserved(Stored.Bytes({ Cursor, Patch.Span.Begin }));
		switch (Patch.Kind)
		{
			case TKind::Id:
				W.String(Node.Id);
				break;
			case TKind::InsertId:
				W.Preserved("\"id\":");
				W.String(Node.Id);
				W.Preserved(",");
				break;
			case TKind::RemoveId:
				break;
			case TKind::Reference:
				W.String(W.Target(Stored.References[Patch.Reference].GetId()));
				break;
			case TKind::Name:
				W.String(Node.Name);
				break;
			case TKind::Parent:
				if (Node.Parent.Id)
					W.String(W.Fragment ? StoredParent(Data, *Node.Parent.Id) : W.Target(*Node.Parent.Id));
				else
					W.Null();
				break;
			case TKind::InsertComponents:
				W.Preserved(",\"components\":");
				[[fallthrough]];
			case TKind::Components:
				WriteArray(W, Node.Components,
					[&](const auto& Id)
					{
						WriteNode(W, Data, FindNode(Data, Id, ""));
					});
				break;
		}
		Cursor = Patch.Span.End;
	}
	W.Preserved(Stored.Bytes({ Cursor, Stored.Node.End }));
	W.LeavePreservedNode();
}

bool SameWireValue(const TPropertyDescriptor& Property, const TFormValue& Value, const TFormValue& Base)
{
	if (Property.GetWireFormat() != TPropertyWireFormat::Decimal)
		return Value == Base;
	const auto WithoutPadding = [](std::string_view Text)
	{
		if (Text.find('.') != Text.npos)
		{
			while (Text.ends_with('0'))
				Text.remove_suffix(1);
			if (Text.ends_with('.'))
				Text.remove_suffix(1);
		}
		return Text;
	};
	return WithoutPadding(std::get<std::string>(Value)) == WithoutPadding(std::get<std::string>(Base));
}

#include "frame_writer.inc"

void WriteNode(TCanonicalWriter& W, const TFormDocumentData& Data, std::size_t Index)
{
	if (Data.Nodes[Index].Frame)
	{
		WriteFrameNode(W, Data, Data.Nodes[Index]);
		return;
	}
	if (Data.Nodes[Index].Opaque)
	{
		WriteOpaqueNode(W, Data, Index);
		return;
	}
	const auto& Node = Data.Nodes[Index];
	auto Object = W.Object();
	if (W.Fragment)
	{
		W.Key(Object, "id");
		W.String(Node.Id);
	}
	W.Key(Object, "class");
	W.String(Node.Class);
	W.Key(Object, "name");
	W.String(Node.Name);
	if (!Node.FragmentParentClass.empty())
	{
		W.Key(Object, "parentClass");
		W.String(Node.FragmentParentClass);
	}
	if (Node.HasParent && (W.Fragment || Node.Id != Data.Root))
	{
		W.Key(Object, "parent");
		if (Node.Parent.Id)
			W.String(W.Fragment ? StoredParent(Data, *Node.Parent.Id) : W.Target(*Node.Parent.Id));
		else
			W.Null();
	}
	std::optional<TCanonicalWriter::TContainer> Properties;
	const auto& Type = W.Classes.PropertyClass(Data, Node);
	for (const auto& P : Node.Properties)
	{
		if (P.Name == "Caption" && DerivedComboCaption(Node, Type))
			continue;
		if (W.IsDefaultTabOrder(Node, P))
			continue;
		const auto& Descriptor = *Type.FindProperty(P.Name);
		if (SameWireValue(Descriptor, P.Value, CanonicalPropertyValue(*Type.FindDefault(P.Name), Descriptor, P.Name)))
			continue;
		W.Key(W.Section(Object, Properties, "properties"), P.Name);
		WriteProperty(W, Type, P);
	}
	W.EndSection(Properties);
	if (!Node.Events.empty())
	{
		W.Key(Object, "events");
		auto Events = W.Object();
		for (const auto& E : Node.Events)
		{
			W.Key(Events, E.Name);
			W.String(E.Symbol);
		}
		W.End(Events);
	}
	if (!Node.Components.empty())
	{
		W.Key(Object, "components");
		WriteArray(W, Node.Components,
			[&](const auto& Id)
			{
				WriteNode(W, Data, FindNode(Data, Id, ""));
			});
	}
	W.End(Object);
}

void WriteHostOrder(TCanonicalWriter& W, const TFormDocumentData& Data, TCanonicalWriter::TContainer& Parent)
{
	std::optional<TCanonicalWriter::TContainer> Object;
	std::map<std::string_view, std::vector<std::string>> Defaults;
	for (const auto& Node : Data.Nodes)
		if (Node.Parent.Id)
			Defaults[*Node.Parent.Id].push_back(Node.Id);
	std::vector<const TFormZOrder*> Orders;
	for (const auto& Order : Data.ZOrder)
		Orders.push_back(&Order);
	if (!W.Fragment)
		std::ranges::sort(Orders, {},
			[&](const auto* Order)
			{
				return W.Target(Order->Container);
			});
	for (const auto* Order : Orders)
	{
		const auto& Entry = *Order;
		const auto& Container = Data.Nodes[FindNode(Data, Entry.Container, "/zOrder")];
		if (!Container.Frame && Container.InheritedFrom.empty())
		{
			if (Entry.Children == Defaults[Entry.Container])
				continue;
			W.Key(W.Section(Parent, Object, "zOrder"), W.Target(Entry.Container));
			WriteArray(W, Entry.Children,
				[&](const auto& Id)
				{
					W.String(W.Target(Id));
				});
			continue;
		}
		std::vector<std::string> Extras;
		std::string Anchor;
		for (const auto& Id : Entry.Children)
		{
			const auto& Child = Data.Nodes[FindNode(Data, Id, "/zOrder")];
			if (!Child.InheritedFrom.empty())
			{
				Anchor = OwnershipPath(Data, Child);
			}
			else
			{
				if (!Anchor.empty())
					Extras.push_back(std::exchange(Anchor, {}));
				Extras.emplace_back(W.Target(Id));
			}
		}
		if (Extras.empty())
			continue;
		W.Key(W.Section(Parent, Object, "zOrder"), OwnershipPath(Data, Container));
		WriteStrings(W, Extras);
	}
	W.EndSection(Object);
}
